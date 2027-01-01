const {createCanvas,loadImage}=require('@napi-rs/canvas'),fs=require('fs'),{spawn}=require('child_process'),{once}=require('events')
const W=1080,H=1350,fps=30,duration=28,C=createCanvas(W,H),g=C.getContext('2d')
const lime='#cefa69',bg='#101216',ink='#101411',paper='#f5f8f3',soft='#bbc6ce',blue='#70d8ff',purple='#c0a4ff',gray='#252931'
const clamp=n=>Math.max(0,Math.min(n,1)),lerp=(a,b,p)=>a+(b-a)*p,ez=(t)=>1-(1-clamp(t))**4,smooth=t=>clamp(t)**2*(3-2*clamp(t)),pulse=t=>Math.exp(-t*3)*Math.sin(t*8)
const S=()=>g.save(),R=()=>g.restore(),images={}
function rect(x,y,w,h,c,r=0){g.fillStyle=c;if(!r)g.fillRect(x,y,w,h);else{g.beginPath();g.roundRect(x,y,w,h,r);g.fill()}}
function line(x,y,a,b,c,w=2){g.beginPath();g.strokeStyle=c;g.lineWidth=w;g.moveTo(x,y);g.lineTo(a,b);g.stroke()}
function dot(x,y,r,c,stroke=0){g.beginPath();g.arc(x,y,r,0,Math.PI*2);if(stroke){g.strokeStyle=c;g.lineWidth=stroke;g.stroke()}else {g.fillStyle=c;g.fill()}}
function clip(x,y,w,h,r=0){g.beginPath();g.roundRect(x,y,w,h,r);g.clip()}
function txt(s,x,y,size,c,weight=700,face='Segoe UI',spacing=0,align='left',max=1700){
  g.font=(Math.round(weight/100)*100)+' '+size+'px "'+face+'"';g.textBaseline='alphabetic';g.textAlign=align;g.letterSpacing=(spacing<0?spacing*.40:spacing)+'px';g.fillStyle=c;let w=g.measureText(s).width;g.fillText(s,x,y,max);return Math.min(w,max)
}
function mono(s,x,y,n,c,align='left'){return txt(s,x,y,n,c,700,'Consolas',.4,align)}
function mark(x,y,k,c){
 S();g.translate(x,y);g.scale(k,k);g.lineCap='round';line(0,32,16,0,c,9);line(17,32,33,0,c,9);line(34,32,42,16,c,9);R()
}
function brand(light,time){
 const c=light?ink:paper
 mark(67,62,.96,light?ink:lime);txt('Armory Lite',131,94,42,c,750,'Segoe UI',-1.8)
 mono('BLOOD  +  C',1015,89,28,c,'right')
 line(64,125,1016,125,light?'#10141140':'#ffffff30')
}
function footer(i,title,t,light){
 const c=light?ink:soft
 mono('0'+(i+1)+' / 07',63,1280,26,c)
 mono(title,1017,1280,26,c,'right')
 for(let j=0;j<7;j++){
   let x=64+j*138;rect(x,1303,123,5,light?'#11171133':'#ffffff30')
   let p=clamp((t-4*j)/4);if(p)rect(x,1303,123*p,5,light?ink:lime)
 }
}
function headline(a,b,t,c=lime,size=111){
 for(let [j,s] of [a,b].entries()){
   let p=ez((t-.065*j)/.43)
   S();clip(40,143+114*j,1010,130);g.globalAlpha=.1+.9*p
   txt(s,60,245+114*j+(1-p)*100,size,j?c:paper,900,'Segoe UI',-5,'left',952);R()
 }
}
function bgart(t,light=false){
 rect(0,0,W,H,light?lime:bg)
 S();clip(0,128,W,1103)
 const cx=light?1000:1040,cy=light?522:868
 g.translate(cx,cy);g.rotate(.12*t)
 const c=light?'#1424081b':'#cefa6915'
 for(let i=0;i<4;i++)dot(0,0,308+42*i,c,1.8)
 for(let i=0;i<144;i++){g.rotate(Math.PI/72);line(0,-442,0,-442-(i%6?12:48),c,i%6?2:4)}
 R()
}
function imageBlock(im,x,y,w,h,r=20,border='#ffffff28',shadow=false){
 if(shadow){S();g.shadowColor='#060b1170';g.shadowBlur=28;g.shadowOffsetY=17;rect(x,y,w,h,bg,r);R()}
 S();clip(x,y,w,h,r);g.drawImage(im,x,y,w,h);R()
 if(border){g.beginPath();g.roundRect(x,y,w,h,r);g.strokeStyle=border;g.lineWidth=2;g.stroke()}
}
function crop(name,sx,sy,sw,sh,x,y,w,r=20){
 let h=sh*w/sw
 S();clip(x,y,w,h,r);g.drawImage(images[name],sx,sy,sw,sh,x,y,w,h);R()
}
function pointer(x,y,t){
 if(t<0)return
 S();g.translate(x,y);let s=1-.18*Math.sin(clamp(t/.24)*Math.PI);g.scale(s,s)
 if(t<.52){g.globalAlpha=1-t/.52;dot(0,0,12+55*ez(t/.52),paper,4);g.globalAlpha=1}
 g.lineJoin='round';g.beginPath();g.moveTo(0,0);g.lineTo(6,53);g.lineTo(19,39);g.lineTo(31,62);g.lineTo(42,56);g.lineTo(29,33);g.lineTo(48,32);g.closePath()
 g.strokeStyle=bg;g.lineWidth=6;g.stroke();g.fillStyle=paper;g.fill();R()
}
function popin(t,delay,x,y,draw){let p=ez((t-delay)/.5);if(p<=0)return;S();g.globalAlpha*=p;g.translate(x,y+52*(1-p));draw();R()}
function opening(t){
 bgart(t,true);brand(true,t)
 txt('My take on',58,250,120,ink,900,'Segoe UI',-6)
 txt('Armoury Crate.',56,375,127,ink,900,'Segoe UI',-6,'left',967)
 let p=ez(t/.72)
 let w=908+36*p+t*5,h=w*642/888
 imageBlock(images.home,540-w/2,432+(1-p)*60-t*2,w,h,24,null,true)
 let n=Math.round(fs.statSync('../ArmoryLite.exe').size/1024)
 txt('~'+n+' KB',60,1221,83,ink,900,'Segoe UI',-4)
 txt('Portable Windows EXE',1015,1210,40,ink,650,'Segoe UI',-1,'right')
}
const fanCode=fs.readFileSync('../ui.blood','utf8').split(/\r?\n/).map(v=>v.trim()).filter(l=>/^fan\(\d+/.test(l))
const rpmCode=fs.readFileSync('../main.blood','utf8').match(/fn rpm\(.+?\n\}/s)[0]
function tokenLine(str,x,y,sz=32){
 for(let token of str.split(/(".*?"|\b(?:if|else|fn|return|i32)\b|\b\d+\b|rpm|fan|raw|d\.left_fan|d\.right_fan)/g)){
   if(!token)continue
   const color=/^"/.test(token)?lime:/^\d/.test(token)?'#ffcb8b':/^(if|else|fn|i32)$/.test(token)?purple:/^(rpm|fan)$/.test(token)?blue:paper
   x+=txt(token,x,y,sz,color,400,'Consolas')
 }
}
function source(t){
 bgart(t);brand(false,t)
 headline('I built the UI','in Blood.',t)
 popin(t,.12,58,438,()=>{
   rect(0,0,964,391,'#1b1e25',23)
   for(let i=0;i<3;i++)dot(37+i*25,38,6,[lime,blue,purple][i])
   mono('ui.blood',916,48,29,soft,'right')
   line(0,76,964,76,'#ffffff20')
   let parts=['fn draw(d: Dashboard) needs { Desktop } {','    // ...','    '+fanCode[0],'    '+fanCode[1],'}']
   for(let j=0;j<parts.length;j++){
      let y=136+j*53
      mono(('0'+(j+1)).slice(-2),28,y,25,'#7b8593')
      if(j===2||j===3){let p=ez((t-.65-.54*(j-2))/.52);rect(78,y-34,853*p,47,'#cefa6911',4);rect(78,y-34,4*p,47,lime)}
      let n=Math.floor(ez((t-.14-.19*j)/.52)*parts[j].length)
      if(j===1)txt(parts[j],99,y,31,'#8d9ba7',400,'Consolas')
      else tokenLine(parts[j].slice(0,n),99,y,32)
   }
 })
 popin(t,.96,62,885,()=>{
   crop('home',30,339,492,67,0,0,953,20)
   let x=950*smooth((t-1.3)/.9);if(x<950)rect(x,0,952-x,132,bg)
 })
 popin(t,.45,63,1113,()=>{
  txt('C connects the app to Windows',0,0,47,paper,600,'Segoe UI',-1)
  txt('and the ASUS hardware.',0,57,47,paper,600,'Segoe UI',-1)
 })
}
function monitoring(t){
 bgart(t);brand(false,t)
 headline('I can check my','laptop at a glance.',t,blue,99)
 const p=ez((t-.1)/.7),q=smooth((t-1.25)/.8)
 let w=950+p*10+q*412
 S();clip(0,408,1080,797)
 let x=540-w/2,y=455+55*(1-p)-q*80
 imageBlock(images.home,x,y,w,w*642/888,24,'#637080',true)
 if(q>0){
 let s=w/888
 S();g.translate(x,y);g.scale(s,s);g.globalAlpha=q
 g.fillStyle='#09101cbb';g.beginPath();g.rect(0,0,888,642);g.roundRect(307,130,274,198,16);g.fill('evenodd')
 g.strokeStyle=blue;g.lineWidth=2;g.beginPath();g.roundRect(307,130,274,198,16);g.stroke()
 R()
 S();g.globalAlpha=q
 rect(0,868,1080,183,bg)
 crop('home',30,339,492,67,62,885,956,24);R()
 }
 R()
 if(q>.05){S();g.globalAlpha=q;rect(0,1030,W,193,bg)
 txt('GPU temperature and both fan speeds,',62,1112,45,paper,600,'Segoe UI',-1,'left',956)
 txt('right on the home screen.',62,1169,45,blue,600,'Segoe UI',-1);R()}
}
function modes(t){
 bgart(t);brand(false,t)
 headline('Quiet work or','gaming?',t,lime)
 let p=smooth((t-.97)/.52)
 let w=950+500*p, x=540-w/2-134*p,y=435-125*p
 S();clip(0,396,1080,795)
 imageBlock(images.device,x,y,w,w*642/888,24,'#ffffff30',true)
 if(p>0){
  g.globalAlpha=clamp(2*p);rect(0,396,1080,807,bg);g.globalAlpha=clamp(p*1.6-.6)
  let off=50*(1-p)
  rect(61,453+off,958,331,'#1a1e24',22)
  txt('ASUS operating mode',95,532+off,48,paper,650,'Segoe UI',-1.3)
  crop('device',418,166,424,46,90,570+off,900,9)
  txt('Turbo needs AC power.',95,733+off,36,soft,500)
  let v=ez((t-1.4)/.56)
  if(v>0){
    S();g.globalAlpha*=v;g.translate(0,50*(1-v))
    rect(61,817,958,319,'#1a1e24',22)
    txt('Battery charge limit',95,895,48,paper,650,'Segoe UI',-1.3)
    crop('device',436,467,406,46,90,933,900,9)
    txt('I can cap charging at 60% or 80%.',95,1093,36,soft,500);R()
  }
  let j=smooth((t-1.62)/.86)
  if(t>1.25){const cx=lerp(234,540,j),cy=lerp(630,990,j);pointer(cx,cy,1)}
 }
 R()
}
function lighting(t){
 bgart(t);brand(false,t)
 headline('One RGB zone.','Any color.',t,'#a1e7ff',107)
 let k=smooth((t-.3)/.6)
 imageBlock(images.lighting,62,435,956,691,22,'#ffffff30',true)
 if(!k)return
 S();g.globalAlpha=k;rect(0,405,1080,808,'#101216f8')
 const swatches=['#ff2424','#ff8000','#ffdf00','#66ff00','#00ffae','#00cdff','#0000ff','#9a44ff','#ff3399','#ffffff']
 let idx=t<1.28?6:t<2.08?8:t<2.91?4:1
 let hue=swatches[idx]
 let arrive=[0,1.28,2.08,2.91],i=idx==6?0:idx==8?1:idx==4?2:3
 S();g.translate(0,(1-k)*50)
 rect(61,457,958,672,'#191c22',26)
 txt('Keyboard lighting',102,534,48,paper,700,'Segoe UI',-1.6)
 mono('STATIC',970,532,30,soft,'right')
 rect(99,583,882,337,'#0d1015',27)
 for(let row=0;row<5;row++)for(let col=0;col<14;col++){
   if(row===4 && col>2 && col<9)continue
   let width=row===4 && col===2?399:51, x=123+58*col,y=610+58*row
   rect(x,y,width,49,hue,9);rect(x+5,y+5,width-10,39,'#212732',6)
 }
 for(let j=0;j<10;j++){let x=149+87*j;if(idx===j)dot(x,1019,36,paper,4);dot(x,1019,27,swatches[j])}
 let next=[8,4,1,1][i],u=smooth((t-(arrive[i+1]||9)+.42)/.42)
 pointer(149+87*lerp(idx,next,u),1020+(1-Math.abs(2*u-1))*-39,t-arrive[i])
 R()
 txt('A preview of the single-zone keyboard.',62,1202,39,soft,550,'Segoe UI',-.8)
 R()
}
function shortcut(t){
 bgart(t);brand(false,t)
 headline('I added popups','for Fn keys.',t,lime,107)
 let p=ez((t-.16)/.5)
 S();g.translate(0,70*(1-p));g.globalAlpha=p
 let a=smooth((t-.75)/.16)-smooth((t-1.0)/.15),b=smooth((t-2.23)/.16)-smooth((t-2.48)/.15)
 const keys=(x,c,press)=>{
   rect(x,782,245,211,'#383f48',29)
   rect(x,758+press*22,245,208,press>.5?lime:'#252a32',29)
   let fg=press>.5?ink:paper
   if(c==='Fn')txt(c,x+122,891+press*22,92,fg,750,'Segoe UI',-3,'center')
   else {let s=c==='down'?1:-1,y=859+press*22;S();g.lineCap='round';line(x+122,y-40*s,x+122,y+40*s,fg,12);line(x+85,y+5*s,x+122,y+42*s,fg,12);line(x+159,y+5*s,x+122,y+42*s,fg,12);R()}
 }
 keys(226,'Fn',Math.max(a,b));keys(609,t<1.92?'down':'up',Math.max(a,b));txt('+',540,891,80,soft,400,'Segoe UI',0,'center')
 let appear=ez((t-.86)/.28)
 if(appear>0){
 S();g.globalAlpha=appear;g.translate(100,433-30*(1-appear));g.scale(2.53,2.53)
 rect(0,0,348,84,'#191c22',9);rect(0,0,4,84,lime)
 let up=t>2.35
 txt(up?'Fn + Up':'Fn + Down',20,26,13,lime,600)
 txt('Keyboard brightness',20,52,19,paper,600,'Segoe UI',-.45)
 txt(up?'High':'Mid',327,52,17,soft,600,'Segoe UI',0,'right')
 rect(20,65,307,4,'#3f454f');rect(20,65,307*(2+ez((t-2.35)/.27))/3,4,lime);R()
 }
 txt('I can see the backlight level',540,1113,49,paper,600,'Segoe UI',-1,'center')
 txt('even with the app minimized.',540,1174,49,paper,600,'Segoe UI',-1,'center')
 R()
}
function ending(t){
 bgart(t,true);brand(true,t)
 const n=fs.statSync('../ArmoryLite.exe').size
 const p=ez(t/.96)
 mono('PORTABLE WINDOWS EXE',65,266,34,ink)
 txt(Math.round(n*p).toLocaleString('en-US'),52,490,223,ink,900,'Segoe UI',-11,'left',973)
 txt('bytes',58,630,153,ink,900,'Segoe UI',-7)
 line(64,702,1016,702,'#0c161370',3)
 popin(t,.3,64,805,()=>{mark(4,-40,1.34,ink);txt('Armory Lite 2.1',91,0,65,ink,800,'Segoe UI',-3)})
 popin(t,.6,64,879,()=>txt('Built with Blood and C for my ASUS TUF F15.',0,0,41,ink,600,'Segoe UI',-1,'left',948))
 popin(t,.23,61,1037,()=>{txt('Explore the code',0,0,72,ink,900,'Segoe UI',-3);rect(0,40,958,112,ink,16);txt('github.com/junaidmugloo/Armoury-Crate',479,111,43,lime,700,'Consolas',0,'center',917)})
}
const titles=['ASUS TUF F15','THE SOURCE','MONITORING','DEVICE CONTROLS','LIGHTING','FN KEYS','ARMORY LITE 2.1']
function frame(t){
 let id=Math.min(6,Math.floor(t/4)),local=t-id*4
 S();[opening,source,monitoring,modes,lighting,shortcut,ending][id](local)
 footer(id,titles[id],t,!id||id==6);R()
 if(id<6 && local>3.8||id>0&&local<.20){
 let u=local<.20?(local+.2)/.4:(local-3.8)/.4
 S();g.translate(-1800+3330*smooth(u),0);g.transform(1,0,-.25,1,0,0)
 rect(0,0,1700,H,bg);rect(48,0,1570,H,id==3?blue:lime);rect(1650,0,90,H,lime);R()
 }
}
async function main(){
 for(let name of ['preview','device','lighting','fn','profiles'])images[name]=await loadImage('.build/'+name+'.bmp')
 images.home=await loadImage('../Preview.png')
 if(process.argv[2]==='samples'){
  const sheet=createCanvas(4*360,2*450),s=sheet.getContext('2d')
  for(let [j,t] of [1.7,6.8,8.99,10.65,14.69,18.4,21.45,26.8].entries()){
   frame(t);s.drawImage(C,j%4*360,Math.floor(j/4)*450,360,450)
   if(j===0)fs.writeFileSync('cover.png',C.toBuffer('image/png'));if(j===7)fs.writeFileSync('repo.png',C.toBuffer('image/png'))
  }
  fs.writeFileSync('sheet.png',sheet.toBuffer('image/png'));return
 }
 const track=fs.readdirSync('.').find(n=>n.endsWith('.wav')&&n.startsWith('music-'))
 const ff=spawn('./node_modules/@ffmpeg-installer/win32-x64/ffmpeg.exe',['-nostdin','-v','error','-y','-f','rawvideo','-pix_fmt','rgba','-s',W+'x'+H,'-r',''+fps,'-i','pipe:0','-i',track,'-t',''+duration,'-vf','scale=out_color_matrix=bt709:out_range=tv,format=yuv420p','-colorspace','bt709','-color_primaries','bt709','-color_trc','bt709','-c:v','libx264','-threads','3','-preset','veryfast','-crf','16','-g','60','-c:a','aac','-b:a','192k','-af','afade=t=out:st=27:d=1','-movflags','+faststart','-metadata','title=Armory Lite | Built with Blood and C','-metadata','comment=https://github.com/junaidmugloo/Armoury-Crate','../Armory-Lite-LinkedIn.mp4'],{windowsHide:true,stdio:['pipe','ignore','inherit']})
 const exit=once(ff,'close')
 for(let i=0;i<duration*fps;i++){frame(i/fps);if(!ff.stdin.write(Buffer.from(C.data())))await once(ff.stdin,'drain');if(i%120===0)console.log(i+' / '+duration*fps)}
 ff.stdin.end();let [rc]=await exit;if(rc!==0)throw Error('Encoding failed '+rc)
}
main().catch(e=>{console.error(e);process.exit(1)})
