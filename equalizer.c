// Playback-only WASAPI loopback. The UI thread owns the stream, the filters
// and the ASUS writes. No audio packets are retained beyond ReleaseBuffer.
#include <initguid.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <mmreg.h>
#include <math.h>
#define EQ_TIMER 8
#define EQ_BANDS 9
typedef struct {
    double gain,a1,a2,z1,z2,energy;
    int level;
} SpectrumBand;
typedef struct {
    IMMDeviceEnumerator *devices;
    IAudioClient *client;
    IAudioCaptureClient *capture;
    WCHAR *endpoint;
    WAVEFORMATEX *format;
    SpectrumBand band[EQ_BANDS];
    ULONGLONG retry,check_device,next_write;
    int active,com,fp,sensitivity,color,sent,failed,previous,base,speed;
} Music;
static Music music={.sensitivity=1};
static int last_effect=-1;

static void filters(Music *m,int rate) {
    // Constant-peak bandpass filters spaced one octave apart.
    for(int i=0;i<EQ_BANDS;i++) {
        double hz=40.0*(1<<i);
        if(hz>=rate*.48) {m->band[i]=(SpectrumBand){0};continue;}
        double w=6.283185307179586*hz/rate,alpha=sin(w)/(2*1.4);
        m->band[i]=(SpectrumBand){.gain=alpha/(1+alpha),
            .a1=-2*cos(w)/(1+alpha),.a2=(1-alpha)/(1+alpha)};
    }
}
static void sample_bands(Music *m,double x) {
    for(int i=0;i<EQ_BANDS;i++) {
        SpectrumBand *b=&m->band[i];
        double y=b->gain*x+b->z1;
        b->z1=b->z2-b->a1*y;
        b->z2=-b->gain*x-b->a2*y;
        b->energy+=y*y;
    }
}
static int spectrum(Music *m,int frames) {
    int group[3]={0};
    for(int i=0;i<EQ_BANDS;i++) {
        SpectrumBand *b=&m->band[i];
        double rms=frames?sqrt(b->energy/frames):0;
        b->energy=0;
        if(!frames || rms<1e-9) b->z1=b->z2=0;
        double gain=(double[]){4,10,26}[m->sensitivity];
        double amplitude=max(0.0,rms-.00025)*gain*(1+.14*i);
        int target=(int)(100*amplitude/(.42+amplitude));
        // Quick attack and a softer decay avoid abrupt on/off flashes.
        b->level=target>b->level ? (target*4+b->level+4)/5 : (b->level*2+target)/3;
        group[i/3]=max(group[i/3],b->level);
    }
    int r=group[0],g=group[1],b=group[2];
    // Accent the strongest band while retaining a dim idle glow.
    int peak=max(r,max(g,b));
    if(!peak) return mix(0,m->base,8);
    int red=4+245*r*r/(100*peak),green=4+245*g*g/(100*peak),blue=8+245*b*b/(100*peak);
    return (red<<16)|(green<<8)|blue;
}
static void release_stream(Music *m) {
    if(m->client) IAudioClient_Stop(m->client);
    if(m->capture) IAudioCaptureClient_Release(m->capture);
    if(m->client) IAudioClient_Release(m->client);
    if(m->devices) IMMDeviceEnumerator_Release(m->devices);
    CoTaskMemFree(m->format);CoTaskMemFree(m->endpoint);
    m->format=NULL;m->endpoint=NULL;m->client=NULL;m->capture=NULL;m->devices=NULL;
    ZeroMemory(m->band,sizeof(m->band));
}
static int format_supported(Music *m) {
    WAVEFORMATEX *f=m->format;
    if(!f || !f->nChannels || f->nChannels>32 || f->nSamplesPerSec<8000 ||
        f->nSamplesPerSec>384000 || f->nBlockAlign!=f->nChannels*(f->wBitsPerSample/8)) return 0;
    DWORD tag=f->wFormatTag;
    if(tag==WAVE_FORMAT_EXTENSIBLE) {
        if(f->cbSize<22) return 0;
        const GUID *sub=&((WAVEFORMATEXTENSIBLE*)f)->SubFormat;
        GUID wave={sub->Data1,0,0x10,{0x80,0,0,0xaa,0,0x38,0x9b,0x71}};
        if(!IsEqualGUID(sub,&wave)) return 0;
        tag=sub->Data1;
    }
    m->fp=tag==WAVE_FORMAT_IEEE_FLOAT;
    return m->fp ? f->wBitsPerSample==32 :
        tag==WAVE_FORMAT_PCM && (f->wBitsPerSample==16 || f->wBitsPerSample==24 || f->wBitsPerSample==32);
}
static int open_stream(Music *m) {
    IMMDevice *out=NULL;
    int ok=SUCCEEDED(CoCreateInstance(&CLSID_MMDeviceEnumerator,NULL,CLSCTX_INPROC_SERVER,
                &IID_IMMDeviceEnumerator,(void**)&m->devices)) &&
        SUCCEEDED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(m->devices,eRender,eMultimedia,&out)) &&
        SUCCEEDED(IMMDevice_GetId(out,&m->endpoint)) &&
        SUCCEEDED(IMMDevice_Activate(out,&IID_IAudioClient,CLSCTX_ALL,NULL,(void**)&m->client)) &&
        SUCCEEDED(IAudioClient_GetMixFormat(m->client,&m->format)) && format_supported(m) &&
        SUCCEEDED(IAudioClient_Initialize(m->client,AUDCLNT_SHAREMODE_SHARED,
            AUDCLNT_STREAMFLAGS_LOOPBACK,2500000,0,m->format,NULL)) &&
        SUCCEEDED(IAudioClient_GetService(m->client,&IID_IAudioCaptureClient,(void**)&m->capture)) &&
        SUCCEEDED(IAudioClient_Start(m->client));
    if(out) IMMDevice_Release(out);
    if(!ok) {release_stream(m);return 0;}
    filters(m,m->format->nSamplesPerSec);
    m->check_device=GetTickCount64()+2000;
    return 1;
}
static int same_output(Music *m) {
    IMMDevice *out=NULL;
    WCHAR *id=NULL;
    int same=SUCCEEDED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(m->devices,eRender,eMultimedia,&out)) &&
        SUCCEEDED(IMMDevice_GetId(out,&id)) && !lstrcmpW(id,m->endpoint);
    CoTaskMemFree(id);
    if(out) IMMDevice_Release(out);
    return same;
}
static double sample_value(const BYTE *p,int bytes,int fp) {
    if(fp) {float v;memcpy(&v,p,4);return isfinite(v)?max(-1.0,min(1.0,v)):0;}
    int32_t v=0;
    memcpy((BYTE*)&v+4-bytes,p,bytes);
    return v/2147483648.0;
}
static int read_stream(Music *m) {
    WAVEFORMATEX *fmt=m->format;
    int total=0,width=fmt->wBitsPerSample/8;
    for(int packet=0;packet<64;packet++) {
        UINT32 frames=0;
        BYTE *data=NULL;
        DWORD flags=0;
        HRESULT hr=IAudioCaptureClient_GetBuffer(m->capture,&data,&frames,&flags,NULL,NULL);
        if(hr==AUDCLNT_S_BUFFER_EMPTY) break;
        if(FAILED(hr)) return -1;
        int channels=fmt->nChannels;
        for(UINT32 f=0;f<frames;f++) {
            double x=0;
            if(data && !(flags&AUDCLNT_BUFFERFLAGS_SILENT)) {
                for(int c=0;c<channels;c++) x+=sample_value(data+f*fmt->nBlockAlign+c*width,width,m->fp);
            }
            sample_bands(m,x/channels);
        }
        total+=frames;
        if(FAILED(IAudioCaptureClient_ReleaseBuffer(m->capture,frames))) return -1;
    }
    return total;
}
static void music_stop(int restore) {
    if(!music.active) return;
    music.active=0;
    KillTimer(window,EQ_TIMER);
    release_stream(&music);
    if(music.com) CoUninitialize();
    music.com=0;
    if(restore && music.sent>=0 && !check_only && tuf_model())
        set_rgb(0,music.previous,music.base,music.speed);
}
static int music_start(int color,int speed) {
    if(check_only || !window || speed<0 || speed>2 || color<0 || color>0xffffff) return 0;
    if(music.active) return 1;
    if(pc_capability(0)<0) return 0;
    HRESULT hr=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
    if(FAILED(hr) && hr!=RPC_E_CHANGED_MODE) return 0;
    music=(Music){.active=1,.com=SUCCEEDED(hr),.sent=-1,.sensitivity=music.sensitivity,
        .base=color,.speed=speed,.previous=last_effect>=0?last_effect:pc_selection(1)};
    if(!SetTimer(window,EQ_TIMER,65,NULL)) {music_stop(0);return 0;}
    return 1;
}
static void music_tick(void) {
    Music *m=&music;
    if(!m->active || check_only) return;
    ULONGLONG now=GetTickCount64();
    if(m->capture && now>=m->check_device) {
        if(!same_output(m)) release_stream(m);
        m->check_device=now+2000;
    }
    if(!m->capture && (now<m->retry || !open_stream(m))) {
        if(now>=m->retry) m->retry=now+2000;
        return;
    }
    int frames=read_stream(m);
    if(frames<0) {release_stream(m);m->retry=now+1000;return;}
    int c=m->color=spectrum(m,frames);
    if(now<m->next_write || c==m->sent) return;
    // Leave the keyboard alone until there is something to react to.
    if(m->sent<0 && c==mix(0,m->base,8)) return;
    int delta=0;
    for(int k=0;k<24;k+=8) delta+=abs(((c>>k)&255)-((m->sent>>k)&255));
    if(m->sent>=0 && delta<10 && c!=mix(0,m->base,8)) return;
    // Temporary static RGB packets only. Never write the firmware's saved effect.
    if(!set_rgb(0,0,c,1)) {m->failed=1;m->next_write=now+2000;return;}
    m->failed=0;m->sent=c;m->next_write=now+100;
}
int pc_audio(int id) {
    if(id>=0 && id<EQ_BANDS) return music.band[id].level;
    if(id==9) return music.sensitivity;
    if(id>=10 && id<=12 && music.active) music.sensitivity=id-10;
    if(id==13) return music.color;
    if(id==14) {
        if(music.failed) return -2;
        if(!music.capture) return -1;
        for(int i=0;i<EQ_BANDS;i++) if(music.band[i].level>1) return 1;
    }
    if(id==15 && music.active) {music_stop(1);return music.previous;}
    return 0;
}
