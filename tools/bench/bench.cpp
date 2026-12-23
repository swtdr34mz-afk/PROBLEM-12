#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <chrono>
using namespace pt;
#ifdef _WIN32
#include <windows.h>
static double cpu(){FILETIME a,b,k,u;GetProcessTimes(GetCurrentProcess(),&a,&b,&k,&u);auto f=[](FILETIME t){return (double)(((unsigned long long)t.dwHighDateTime<<32)|t.dwLowDateTime)*1e-7;};return f(k)+f(u);}
static void noX(){}
#else
#include <sys/resource.h>
#include <dlfcn.h>
#include <unistd.h>
static double cpu(){rusage u;getrusage(RUSAGE_SELF,&u);return u.ru_utime.tv_sec+u.ru_stime.tv_sec+1e-6*(u.ru_utime.tv_usec+u.ru_stime.tv_usec);}
static int ign(void*,void*){return 0;}
static void noX(){if(void*h=dlopen("libX11.so.6",RTLD_NOW))((void*(*)(int(*)(void*,void*)))dlsym(h,"XSetErrorHandler"))(ign);}
#endif
static double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
static double pt0=0,paintT=0;static int paints=0;static double area=0;static juce::Rectangle<int> lastClip;
struct Mark:juce::Component{bool end;Mark(bool e):end(e){setInterceptsMouseClicks(false,false);}
 void paint(juce::Graphics&g)override{if(!end)pt0=now();else{paintT+=now()-pt0;paints++;lastClip=g.getClipBounds();area+=(double)lastClip.getWidth()*lastClip.getHeight();}}};
static int loops=0;
struct Host:juce::Component{Host(){setOpaque(true);}void paint(juce::Graphics&g)override{g.fillAll(juce::Colours::black);}void childBoundsChanged(juce::Component*c)override{setSize(c->getWidth(),c->getHeight());}};
struct Bench{
 Problem12Processor proc; juce::AudioBuffer<float> buf{2,512};
 void blocks(int n,juce::MidiBuffer m={}){for(int i=0;i<n;i++){buf.clear();proc.processBlock(buf,m);m.clear();}}
 void audio(const char*n){double c=cpu();blocks(940);std::printf("  audio %-26s %6.1f %% of a core\n",n,(cpu()-c)/(940*512/48000.0)*100);}
 void chord(int k){juce::MidiBuffer m;for(int i=0;i<k;i++)m.addEvent(juce::MidiMessage::noteOn(1,40+i*4,(juce::uint8)100),i);blocks(1,m);}
 void off(){juce::MidiBuffer m;for(int i=0;i<128;i++)m.addEvent(juce::MidiMessage::noteOff(1,i),0);blocks(1,m);blocks(3000);}
 void gui(const char*n,std::function<void(int)> f){auto*mm=juce::MessageManager::getInstance();double t0=now(),guiT=0,c0;int i=0;paints=0;paintT=0;area=0;loops=0;double w=0;
  while(now()-t0<5){double s=now();blocks(3);f(i++);c0=cpu();double w0=now();mm->runDispatchLoopUntil(5);while(now()-s<0.032){mm->runDispatchLoopUntil(2);loops++;}guiT+=cpu()-c0;w+=now()-w0;}
  std::printf("  window %-25s %6.1f %% of a core\n",n,guiT/(now()-t0)*100);double T=now()-t0;std::printf("      paints %.0f/s, %.2f ms each, last clip %s, mean area %.0f px, in loop %.0f %%, loops %.0f/s\n",paints/T,paints?paintT/paints*1000:0,lastClip.toString().toRawUTF8(),paints?area/paints:0,w/T*100,loops/T);}
};
int main(int c,char**v){juce::ScopedJuceInitialiser_GUI g;auto bp=std::make_unique<Bench>();auto&b=*bp;auto&p=b.proc;float scale=c>1?atof(v[1]):1;
 p.setPlayConfigDetails(0,2,48000,512);p.prepareToPlay(48000,512);
 for(int pr=0;c>9&&pr<4;pr++){p.setCurrentProgram(pr);b.blocks(200);std::printf("program %d %s\n",pr,p.getProgramName(pr).toRawUTF8());
  b.audio("silent (never played)");b.chord(6);b.audio("6 notes");b.off();b.audio("silent again");}
 {p.setCurrentProgram(1);auto par=[&](const char*id,float v){if(auto*q=p.apvts.getParameter(id))q->setValueNotifyingHost(v);};
  for(int hi=0;hi<2;hi++)for(int mode=0;mode<2;mode++){par("voices",1);par("quality",hi);p.setCurrentProgram(1);par("voices",1);par("quality",hi);p.pp(G_LAYER_MODE)->setValueNotifyingHost(mode?0.5f:0.0f);b.blocks(50);b.chord(12);
  b.audio(juce::String(juce::String(hi?"HIGH":"ECO")+(mode?" stack":" single")+", 12 keys").toRawUTF8());b.off();}
  p.setCurrentProgram(1);par("voices",0);b.blocks(50);}
 double t=now();std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());ed->setSize(Problem12Panel::W*scale,Problem12Panel::H*scale);static Mark m0(false),m1(true);ed->addAndMakeVisible(m0,0);m0.setBounds(ed->getLocalBounds());m0.toBack();ed->addAndMakeVisible(m1);m1.setBounds(ed->getLocalBounds());m1.setAlwaysOnTop(true);static Host host;host.addAndMakeVisible(*ed);host.setSize(ed->getWidth(),ed->getHeight());host.setVisible(true);noX();host.addToDesktop(0);noX();if(c>2)if(auto*pe=ed->getPeer())pe->setCurrentRenderingEngine(atoi(v[2]));{auto*pe=ed->getPeer();std::printf("engine %s\n",pe->getAvailableRenderingEngines()[pe->getCurrentRenderingEngine()].toRawUTF8());}ed->setVisible(true);
 juce::MessageManager::getInstance()->runDispatchLoopUntil(3000);std::printf("open %.1f s\n",now()-t);

 Problem12Panel*pan=nullptr;for(auto*k:ed->getChildren())if(auto*q=dynamic_cast<Problem12Panel*>(k))pan=q;
 p.setCurrentProgram(1);b.blocks(100);
 auto set=[&](juce::RangedAudioParameter*q,int i){q->setValueNotifyingHost(0.5f+0.4f*std::sin(i*0.1f));};
 auto all=[&](const char*t){std::printf("%s\n",t);for(int k=0;k<4;k++)p.setValue(0,lfoP(k,LF_AMT),0);
  b.gui("idle",[](int){});
  for(int k=0;k<4;k++){p.setValue(0,lfoP(k,LF_AMT),80);p.setValue(0,lfoP(k,LF_FREQ),60+k*9);} b.chord(6);
  b.gui("notes, 4 LFOs",[](int){}); std::printf("     lfo %.2f\n",p.lfoNow[0][0].load());
  b.gui("cutoff automated",[&](int i){set(p.lp(0,L_CUTOFF),i);});
  b.gui("osc shape+delay automated",[&](int i){set(p.lp(0,oscP(0,O_LEVEL)),i);set(p.lp(0,dlyP(0,D_AMT)),i);});
  b.gui("a knob touched, turning",[&](int i){set(p.lp(0,L_CUTOFF),i);pan->touch("Cutoff",[&]{return juce::String(p.value(0,L_CUTOFF));});});
  b.gui("ten knobs automated",[&](int i){for(int k=0;k<10;k++)set(p.lp(0,k*7),i);});};
 {double c=cpu(),t1=now();for(int i=1;i<=5;i++){ed->setSize((int)(Problem12Panel::W*scale)-i*40,(int)((Problem12Panel::W*scale-i*40)*Problem12Panel::H/Problem12Panel::W));juce::MessageManager::getInstance()->runDispatchLoopUntil(400);}
 std::printf("  one step of resizing: %.2f s cpu\n",(cpu()-c)/5);(void)t1;}
 {double c=cpu(),t1=now();for(int i=0;i<40;i++){int w=(int)(Problem12Panel::W*scale)-200+i*5;ed->setSize(w,w*Problem12Panel::H/Problem12Panel::W);juce::MessageManager::getInstance()->runDispatchLoopUntil(30);}
 double t2=now();std::printf("  dragging the corner, 40 steps: %.2f s, %.2f s cpu\n",t2-t1,cpu()-c);juce::MessageManager::getInstance()->runDispatchLoopUntil(1500);}
 all("studio light");if(c>3){auto im=juce::createSnapshotOfNativeWindow(ed->getPeer()->getNativeHandle());juce::FileOutputStream os(juce::File::getCurrentWorkingDirectory().getChildFile(v[3]));juce::PNGImageFormat().writeImageToStream(im,os);}
 for(int s=1;s<rvart::NSCENES;s++){pan->applyLight(rvart::scene(s),true);juce::MessageManager::getInstance()->runDispatchLoopUntil(3000);std::printf("scene %d %s: ",s,rvart::sceneName(s));b.gui("notes, 4 LFOs",[](int){});}
 pan->applyLight(rvart::scene(0),true);
 std::fflush(stdout);std::_Exit(0);}
