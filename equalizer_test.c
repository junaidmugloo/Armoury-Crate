// Standalone tests. Sine samples only exist in memory and never play.
// --endpoint opens the default output and closes it without reading packets.
#include "native.c"
#define CHECK(x) do { if(!(x)) {fprintf(stderr,"Failed at %d: %s\n",__LINE__,#x);return 1;} } while(0)
int main(int argc,char **argv) {
    Music m={.base=0xff00aa,.sensitivity=1};
    int rates[]={44100,48000,96000};
    for(int r=0;r<3;r++) for(int bin=0;bin<EQ_BANDS;bin++) {
        filters(&m,rates[r]);
        int frames=rates[r]/10;
        for(int i=0;i<frames;i++)
            sample_bands(&m,.07*sin(6.283185307179586*40*(1<<bin)*i/rates[r]));
        int color=spectrum(&m,frames);
        for(int j=0;j<EQ_BANDS;j++) if(j!=bin) CHECK(m.band[bin].level>m.band[j].level);
        int strongest=(color>>(16-8*(bin/3)))&255;
        for(int j=0;j<3;j++) if(j!=bin/3) CHECK(strongest>((color>>(16-8*j))&255));
        for(int j=0;j<16;j++) color=spectrum(&m,0);
        CHECK(color==mix(0,m.base,8));
    }
    BYTE samples[]={0,0,0,0x80};
    for(int w=2;w<=4;w++) CHECK(sample_value(samples+4-w,w,0)==-1.0);
    float f=.75f;
    CHECK(sample_value((BYTE*)&f,4,1)==.75);
    int previous=0;
    for(int i=0;i<3;i++) {
        m.sensitivity=i;
        filters(&m,48000);
        for(int j=0;j<3000;j++) sample_bands(&m,.012*sin(6.283185307179586*640*j/48000));
        spectrum(&m,3000);
        CHECK(m.band[4].level>previous);
        previous=m.band[4].level;
    }
    CHECK(toast_info(FN_LEFT,4) && !wcscmp(value_text,L"Equalizer"));
    CHECK(valid_scene((int[]){4,255,1,3,1}) && !valid_scene((int[]){5,255,1,3,1}));
    puts("PASS: 27 band tests, color response, silence, PCM/float, gain, popup and profile.");
    if(argc==2 && !strcmp(argv[1],"--endpoint")) {
        CHECK(SUCCEEDED(CoInitializeEx(NULL,COINIT_APARTMENTTHREADED)));
        CHECK(open_stream(&m));
        CHECK(same_output(&m));
        printf("Playback stream verified: %lu Hz, %u channels, %u-bit, float=%d\n",
               m.format->nSamplesPerSec,m.format->nChannels,m.format->wBitsPerSample,m.fp);
        release_stream(&m);
        CoUninitialize();
    }
    return 0;
}
