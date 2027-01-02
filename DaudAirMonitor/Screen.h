#pragma once
#include "Draw.h"
#include "OutdoorData.h"
#include "HomeLink.h"
#include "PanelSettings.h"
#include "ClockType.h"
#include "Splash.h"

namespace panelui {
using namespace ink;
using namespace room;
struct Link {
    roomhome::Panel home;
    outdoors::Snapshot out;
    bool direct=true, up=false, login=false, mdns=false;
    char apName[32]{}, apKey[16]{}, url[40]{}, webKey[33]{};
    struct Found { char name[33]; int rssi; bool secure; };
    Found found[8]{};
    int foundCount=0;
    bool scanning=false;
    char savedName[33]{};
};
// Keep the last outdoor AQI visibly marked "Held" for the existing
// grace interval. The Overview itself always keeps the new layout,
// so losing the outdoor feed no longer rearranges the indoor readings.
struct Hold {
    bool wide=false;
    Time shownAt=0, missingAt=0;
    static constexpr Time dwell=300000;
    bool update(Time now,bool available) {
        if(!wide) {
            if(!available) return false;
            wide=true; shownAt=now; missingAt=0;
            return true;
        }
        if(available) {missingAt=0; return false;}
        if(!missingAt) missingAt=now;
        if(now>=shownAt+dwell && now>=missingAt+dwell) {
            wide=false; missingAt=0;
            return true;
        }
        return false;
    }
};
struct Screen:Canvas {
    int page=0, series=0, field=PM25, rangeBack=1;
    bool usa=true, preferredUSA=true, toggleScale=false;
    Hold hold;
    // Configured sources do not make an offline outdoor tile visible.
    bool outdoorOnline=false, outdoorGrace=false;
    Time outdoorLostAt=0;
    bool syncOutdoor(Time now,bool online){
        online=online&&outdoorEnabled();
        const bool old=outdoorVisible();
        if(!outdoorEnabled()){outdoorOnline=outdoorGrace=false;}
        else if(online){outdoorOnline=true;outdoorGrace=false;}
        else if(outdoorOnline){outdoorOnline=false;outdoorGrace=true;outdoorLostAt=now;}
        else if(outdoorGrace&&now-outdoorLostAt>=Hold::dwell)outdoorGrace=false;
        if(!outdoorVisible()&&(page==5||(page==6&&rangeBack==5)))goHome();
        return old!=outdoorVisible();
    }
    bool outdoorVisible()const{return outdoorEnabled()&&(outdoorOnline||outdoorGrace);}
    enum class SettingsPane : uint8_t { Menu, Display, Schedule, Connectivity, Alerts, Device, DateTime, Location, Measurements, Personalization, About, ApiKeys, DisplayGroup, AirGroup, OutdoorGroup, DeviceGroup, ClockFormat, Reset, ChangePin };
    // On-device PIN is separate from the browser password. Do not render or log it.
    char settingsPin[5]="1234", pinInput[5]{}, pinNew[5]{};
    bool settingsUnlocked=false,pinDirty=false,pinSaveError=false;
    uint8_t pinStage=0;
    const char *pinMessage="";
    SettingsPane pinDestination=SettingsPane::Menu;
    static bool validPin(const char *p){return p&&strlen(p)==4&&strspn(p,"0123456789")==4;}
    void lockSettings(){settingsUnlocked=false;memset(pinInput,0,sizeof pinInput);memset(pinNew,0,sizeof pinNew);pinStage=0;pinMessage="";}
    SettingsPane pane=SettingsPane::Menu, personalParent=SettingsPane::DeviceGroup;
    deviceprefs::Options options;
    bool optionsDirty=false,optionsError=false,resetConfirm=false,resetRequest=false;
    static constexpr int mainTop=58, metricY=352, metricH=112;
    static constexpr int metricIds[]={TEMP,CO2,PM25,PM10,RH};
    static constexpr int graphIds[]={PM25,PM10,CO2,TEMP,RH,NOX,VOC,PM1,PM4};
    int64_t utcOffset()const{return int64_t(options.utcMinutes)*60;}
    int graphFor(int id)const{for(int i=0;i<FIELDS;i++)if(graphIds[i]==id)return i;return 0;}
    SettingsPane parent()const{
        switch(pane){
        case SettingsPane::Display:case SettingsPane::Schedule:return SettingsPane::DisplayGroup;
        case SettingsPane::Personalization:return personalParent;
        case SettingsPane::Measurements:case SettingsPane::Alerts:return SettingsPane::AirGroup;
        case SettingsPane::Location:case SettingsPane::ApiKeys:return SettingsPane::OutdoorGroup;
        case SettingsPane::Device:case SettingsPane::About:case SettingsPane::Reset:case SettingsPane::ChangePin:return SettingsPane::DeviceGroup;
        case SettingsPane::ClockFormat:return SettingsPane::DateTime;
        default:return SettingsPane::Menu;
        }
    }
    void backSettings(){openSettings(parent());}
    void goHome(){lockSettings();page=0;netUi=0;editor=Editor::None;showCatalog=false;clearSecret();timeEditing=false;}
    void openTrend(int id=PM25){lockSettings();series=graphFor(id);page=2;}
    void clearSecret(){memset(draft,0,sizeof draft);reveal=false;}

    panelprefs::Config prefs;
    panelprefs::Clock clock;
    panelprefs::TimePrefs timePrefs;
    panelprefs::DateEdit timeDraft;
    panelprefs::TimeAction timeAction=panelprefs::TimeAction::None;
    int64_t networkEpoch=0;
    bool timeEditing=false,timePrefsError=false;
    panelprefs::Mode activeMode=panelprefs::Mode::Normal;
    panelprefs::Request screenRequest=panelprefs::Request::None;
    bool scheduleApply=false, schedulePaused=false;
    bool prefsDirty=false, alertPrefsDirty=false, prefsError=false, prefsStored=false, touchAvailable=true;
    unsigned alertMask=0;
    int netUi=0, netTop=0;
    bool shift=false, symbols=false, reveal=false;
    bool askScan=false, askJoin=false, askForget=false, askHome=false, askWeb=false;
    char target[33]{}, draft[161]{};
    enum Act { ACT_NONE, ACT_CHAR, ACT_SHIFT, ACT_BACK, ACT_SPACE, ACT_JOIN, ACT_MODE, ACT_SHOW, ACT_LIST };
    struct Spot { int x,y,w,h; const char *label; int act; char ch; };
    explicit Screen(Color *p):Canvas(p) {}
    void openSettings(SettingsPane destination=SettingsPane::Menu) {
        if(page!=3||!settingsUnlocked){
            lockSettings();clearSecret();editor=Editor::None;timeEditing=false;
            pinDestination=destination;page=7;return;
        }
        page=3;pane=destination;pinStage=0;pinMessage="";memset(pinInput,0,sizeof pinInput);memset(pinNew,0,sizeof pinNew);netUi=0;netTop=0;memset(draft,0,sizeof draft);timeEditing=false;
        reveal=false;shift=false;symbols=false;editor=Editor::None;showCatalog=false;restartConfirm=false;clearConfirm=-1;resetConfirm=false;
    }
    bool tap(int x,int y,bool onLan=false, Link *link=nullptr) {
        if(x<0 || x>=800 || y<0 || y>=480) return false;
        if(page==7){if(y<55&&x>=738){goHome();return true;}return tapPin(x,y,false);}
        if(page==3&&!settingsUnlocked){openSettings();return true;}
        // Main screen: dedicated Trend and Settings icons; all secondary
        // screens use a Home icon. There is no hidden bottom navigation.
        if(y<55){
            if(x>=738){if(page==0)openSettings();else goHome();return true;}
            if(page==0&&x>=676&&x<738){openTrend();return true;}
            if(page==0&&x>=604&&x<676){openSettings(SettingsPane::Connectivity);return true;}
            if(page!=0&&x>=604&&x<675){openSettings(SettingsPane::Connectivity);return true;}
            if(x<300&&alertMask&&page==0){openSettings(SettingsPane::Alerts);return true;}
        }
        if(page==6 && y>=58 && y<=121 && x>=598){page=rangeBack;return true;}
        if(page==5 && y>=110 && y<=299) {
            if(!outdoorEnabled()){openSettings(SettingsPane::OutdoorGroup);return true;}
            field=x<400?guide::WEATHER:(outdoorUS()?guide::US_AQI:guide::INDIA_AQI);rangeBack=5;page=6;return true;
        }
        if(page==1){
            if(y>=64&&y<101&&x>=16&&x<160){openSettings(SettingsPane::AirGroup);return true;}
            if(y>=64&&y<101&&x>=616&&x<784){openSettings(SettingsPane::Alerts);return true;}
            if(y>=104&&y<404&&x>=16&&x<784){
                int r=(y-104)/103,c=(x-16)/260;
                if(r>=3||c>=3||(x-16)%260>=248||(y-104)%103>=94)return false;
                const int ids[]={PM1,PM25,PM4,PM10,CO2,TEMP,RH,VOC,NOX};
                openTrend(ids[r*3+c]);return true;
            }
        }
        if(page==3)return tapSettings(x,y,onLan,link);
        if(page==4 && x>=20&&x<340&&y>=60&&y<104){openSettings(SettingsPane::Connectivity);return true;}
        if(page==4 && (!onLan||!options.matter) && x>=220 && x<580 && y>=270 && y<345){openSettings(SettingsPane::Connectivity);return true;}
        if(onLan && options.matter && page==4 && x>=358 && x<738 && y>=303 && y<=384) {askHome=true;return true;}
        if(page==2 && y>=61 && y<131 && x>=363 && x<774) {series=(x-363)/137;return true;}
        if(page==2&&y>=416&&y<470&&x>=530){field=graphIds[series];rangeBack=2;page=6;return true;}
        if(page==0) {
            if(y>=mainTop&&y<mainTop+284){
                if(x>=570&&x<784&&outdoorVisible()){page=5;return true;}
                if(x>=346&&x<784){page=1;return true;}
                // The clock card is deliberately not a touch target.
            }
            if(y>=metricY&&y<metricY+metricH&&x>=16&&x<784){
                int i=(x-16)/155;
                if(i<5&&(x-16)%155<148){openTrend(metricIds[i]);return true;}
            }
        }
        return false;
    }
    static void format(char *s,size_t len,float n,bool fractional=false) {
        if(!isfinite(n)) snprintf(s,len,"--");
        else snprintf(s,len,fractional ? "%.1f" : "%.0f",fractional?double(roundf(n*10.f)/10.f):double(roundf(n)));
    }
    void wind(int x,int y,Color c) {
        line(x-14,y-7,x-3,y-7,3,c);arc(x-3,y-11,4,195,450,3,c);
        line(x-16,y,x+9,y,3,c);arc(x+9,y-5,5,207,450,3,c);
        line(x-11,y+7,x+4,y+7,3,c);arc(x+4,y+11,4,270,521,3,c);
    }
    void signal(int x,int y,Color c) {
        arc(x,y+7,18,226,314,2.7f,c);arc(x,y+7,11,226,314,2.7f,c);disk(x,y+5,2.6f,c);
    }
    void face(int x,int y,int n,int colorIndex,int faceR=44) {
        Mood m=mood(n);
        Color c=colorIndex<0?track:bands[colorIndex>5?5:colorIndex];
        disk(x,y,faceR,c);
        auto sc=[faceR](float v){return v*faceR/44.f;};
        if(m==WAIT){for (int dx : {-16,0,16}) disk(x+sc(dx),y,sc(4),dim);return;}
        for(int k:{-1,1}){
            float xx=x+k*sc(15);
            line(xx,y-sc(12),xx,y-sc(6),sc(7),dark);
            if(m==HAPPY) line(x+k*sc(22),y+sc(3),x+k*sc(26),y+sc(3),sc(5),mix(c,dark,48));
            if(m==SAD) line(xx-k*sc(6),y-sc(21),xx+k*sc(4),y-sc(17),sc(3.5f),dark);
        }
        if(m==HAPPY) arc(x,y-sc(1),sc(20),30,150,sc(5),dark);
        if(m==NEUTRAL) line(x-sc(14),y+sc(13),x+sc(14),y+sc(13),sc(5),dark);
        if(m==SAD) arc(x,y+sc(28),sc(19),215,325,sc(5),dark);
    }
    void fit(int x,int baseline,const char *src,Font f,Color color,int maxWidth){
        if(width(src,f)<=maxWidth){print(x,baseline,src,f,color);return;}
        char value[120];snprintf(value,sizeof value,"%.110s",src);
        int n=strlen(value);
        while(n>0 && width(value,f)+width("...",f)>maxWidth)value[--n]=0;
        strcat(value,"...");print(x,baseline,value,f,color);
    }
    bool outdoorUS()const{return custom.location.api.outdoorUS(usa);}
    bool outdoorEnabled()const{return options.wifi&&outsideSettings::ENABLED&&custom.location.api.active();}
    int indoorScore(const View &v) const {
        return usa ? usPair(v.fine,v.coarse) : v.index;
    }
    int scoreColor(int n) const {
        if(n<0) return -1;
        return usa ? guide::outsideAQI(n).color : band(n);
    }
    const char *scoreWord(int n,const View &v) const {
        if(n<0) return v.state;
        return usa ? guide::outsideAQI(n).word : label(n);
    }
    void gearIcon(int x,int y,Color c){
        arc(x,y,8,0,360,3,c);disk(x,y,2,c);
        for(int k=0;k<8;++k){float u=cosf(45*k*rad),v=sinf(45*k*rad);line(x+10*u,y+10*v,x+14*u,y+14*v,3,c);}
    }
    void chartIcon(int x,int y,Color c){
        line(x-13,y+10,x-5,y+1,3,c);line(x-5,y+1,x+2,y+6,3,c);line(x+2,y+6,x+13,y-10,3,c);
        line(x+5,y-10,x+13,y-10,3,c);line(x+13,y-10,x+13,y-2,3,c);
    }
    void homeIcon(int x,int y,Color c){
        line(x-13,y-1,x,y-13,3,c);line(x,y-13,x+13,y-1,3,c);
        line(x-10,y-2,x-10,y+12,3,c);line(x+10,y-2,x+10,y+12,3,c);
        line(x-10,y+12,x-3,y+12,3,c);line(x+3,y+12,x+10,y+12,3,c);
        line(x-3,y+12,x-3,y+3,3,c);line(x+3,y+12,x+3,y+3,3,c);
    }
    void header(const View &v,const Link &net){
        const bool main=page==0;
        if(!main){wind(30,27,mint);fit(53,34,custom.name,title,text,245);}
        else if(alertMask){disk(29,27,4,gold);print(42,34,alertMask==3?"AQI + CO₂ alert":alertMask==1?"AQI alert":"CO₂ alert",nav,gold);}
        const char *mode=!options.wifi?"Wi-Fi off":net.up?(net.direct?"Direct Wi-Fi":"Wi-Fi connected"):"Connecting";
        // A setup hotspot is not a connection to home Wi-Fi.
        const bool connected=options.wifi&&net.up&&!net.direct;
        Color c=connected?blue:dim;
        // The main page shows only the icon. Detailed status is in Settings.
        if(!main)right(600,33,mode,small,options.wifi&&net.up?blue:dim);
        box(613,5,54,45,12,card);signal(640,26,c);
        if(!connected)line(625,12,655,41,3,gold);
        if(main){box(680,5,52,45,12,card);chartIcon(706,28,mint);}
        box(740,5,52,45,12,card);
        if(main)gearIcon(766,28,text);else homeIcon(766,27,mint);
    }
    void wifiOffNotice(){
        fill(0,0,800,480,bg);box(90,128,620,224,24,card);
        signal(400,180,dim);line(381,161,419,198,3,gold);
        center(400,240,"Wi-Fi is off.",title,text);
        center(400,282,"Turn it on for web server and outside data.",nav,dim);
    }
    void bigDial(const View &v) {
        const int x=182,y=243,r=126,n=indoorScore(v),col=scoreColor(n);
        box(16,60,332,344,22,card);
        print(38,94,"Particle AQI",nav,text);
        right(326,93,v.samples>=55?(usa?"US · 1 min est.":"India · 1 min est."):(usa?"US · est.":"India · est."),small,dim);
        const float ends[]={0,50,100,200,300,400,500};
        for(int j=0;j<6;++j) {
            float start=140+ends[j]*.52f,end=140+ends[j+1]*.52f;
            arc(x,y,r,start+(j?3.7f:0),end-(j<5?3.7f:0),11,n<0?track:bands[j]);
        }
        for (int j=0;j<=50;j++) {
            float a=(140+j*5.2f)*rad,dx=cosf(a),dy=sinf(a);
            line(x+dx*114,y+dy*114,x+dx*(j%5?111:107),y+dy*(j%5?111:107),j%5?1.3f:2.f,j%5?track:dim);
        }
        if(n>=0) {
            float shown=!usa && n==SEVERE ? 450.f : float(n>500?500:n);
            float a=(140+.52f*shown)*rad;
            float u=x+cosf(a)*r,w=y+sinf(a)*r;
            disk(u,w,12,bg);disk(u,w,9.5,text);disk(u,w,5,col<0?text:bands[col]);
        }
        face(x,194,n,col);
        char val[12]="--";
        if(n>=0) snprintf(val,sizeof val,"%d%s",n,!usa && n==SEVERE?"+":"");
        center(x,302,val,score,col<0?dim:tone(col),-2);
        int fine=usa?usSubIndex(v.fine,true):subIndex(v.fine,true);
        int coarse=usa?usSubIndex(v.coarse,false):subIndex(v.coarse,false);
        const char *lead=n<0?"Awaiting particles":fine==coarse?"Both contribute":fine>coarse?"PM2.5 leads":"PM10 leads";
        center(x,337,lead,small,dim);
        center(x,380,n<0?v.state:scoreWord(n,v),title,n<0?gold:bands[col<0?0:col]);
    }
    void pmDial(int x,const char *name,float value,float scale,guide::Rating grade) {
        Color c=tone(grade.color);
        int y=191;
        center(x,97,name,nav,text);
        arc(x,y,76,145,395,10,track);
        if(isfinite(value)) {
            float a=145+250*fminf(1.f,fmaxf(0.f,value/scale));
            arc(x,y,76,145,a,10,c);
            float u=x+76*cosf(a*rad),v=y+76*sinf(a*rad);
            disk(u,v,7.5,c);disk(u,v,3.6,dark);
        }
        char s[18]; format(s,sizeof s,value,value<100);
        center(x,201,s,strlen(s)>4?number:gauge,c,-1);
        center(x,229,"µg/m³",body,dim);
        center(x,258,grade.word,small,c);
    }
    void mini(int x,int k,const Values &raw) {
        const int ids[]={CO2,TEMP,RH};
        float value=raw[ids[k]];
        guide::Rating grade=guide::reading(raw,ids[k]);
        const char *names[]={"CO₂","Temp","Humidity"};
        const char *units[]={"ppm","°C","% RH"};
        Color c=dim;
        int a=x-(width(names[k],small)+27)/2+8, y=309;
        if(!k) {
            disk(a-5,y+3,3,c);disk(a+5,y+3,3,c);disk(a,y-5,3.7,c);
        } else if(k==1) {
            disk(a,y+5,4.7,c);line(a,y-7,a,y+4,6.4,c);line(a,y-7,a,y+1,2,card);
        } else {
            disk(a,y+3,6,c);line(a,y-7,a-4,y+1,3.8,c);line(a,y-7,a+4,y+1,3.8,c);
            line(a,y-4,a,y+3,5,c);disk(a-2,y+4,1.4,card);
        }
        print(a+17,y+5,names[k],small,c);
        char s[18];format(s,sizeof s,value,k!=0);
        center(x,357,s,number,tone(grade.color),-1);
        char caption[42];snprintf(caption,sizeof caption,"%s · %s",units[k],grade.word);
        center(x,385,caption,small,dim);
    }
    void home(const View &v) {
        bigDial(v);box(360,60,424,213,22,card);
        fill(571,86,1,162,border);
        pmDial(466,"PM2.5",v.fine,250,usa?guide::usParticles(v.fine,true):guide::pm(v.fine,true));
        pmDial(678,"PM10",v.coarse,430,usa?guide::usParticles(v.coarse,false):guide::pm(v.coarse,false));
        box(360,285,424,119,22,card);
        for(int x:{501,642})fill(x,303,1,83,border);
        mini(431,0,v.raw);mini(572,1,v.raw);mini(713,2,v.raw);
    }
    void all(const View &v) {
        const int ids[]={PM1,PM25,PM4,PM10,CO2,TEMP,RH,VOC,NOX};
        control(16,64,144,36,"< Air Quality");
        print(175,89,"All readings",title,text);
        right(602,87,"Tap for trends",small,dim);
        control(616,64,168,36,alertMask?"Active alerts":"Alert setup");
        for(int j=0;j<9;++j) {
            int m=ids[j],x=16+(j%3)*260,y=104+(j/3)*103;
            box(x,y,248,94,17,card);
            auto grade=guide::reading(v.raw,m,usa);
            Color c=tone(grade.color);
            print(x+16,y+29,guide::name(m),nav,text);
            right(x+232,y+28,grade.word,small,c);
            char s[18]; format(s,sizeof s,m==TEMP?custom.displayTemp(v.raw[m]):v.raw[m],m!=CO2 && (m<=TEMP || (v.raw[m]!=floorf(v.raw[m]))));
            print(x+16,y+73,s,number,c,-1,-1);right(x+230,y+71,m==TEMP?custom.unit():guide::unit(m),body,dim);
        }
    }
    void ranges(const View &v,const outdoors::Snapshot &o){
        auto info=guide::legend(field,usa);
        bool india=field==guide::INDIA_AQI;
        bool us=field==guide::US_AQI;
        bool outsideField=field>=FIELDS;
        bool air=india||us;
        auto g=!outsideField?guide::reading(v.raw,field,usa):us?o.airGrade():india?o.scaleGrade(false):o.tempGrade();
        char val[25],top[90];
        if(outsideField){
            float current=air?(us?(o.hasUs()?float(o.us):NAN):(o.hasIndia()?float(o.india):NAN)):(o.hasTemp()?o.temp:NAN);
            format(val,sizeof val,air?current:custom.displayTemp(current),!air);
            snprintf(top,sizeof top,"%s   %s%s",us?"Outdoor US AQI":india?"Outdoor India AQI":"Outdoor temp",val,air?"":custom.fahrenheit?" °F":" °C");
        }else{
            format(val,sizeof val,field==TEMP?custom.displayTemp(v.raw[field]):v.raw[field],field!=CO2);
            snprintf(top,sizeof top,"%s   %s %s",guide::name(field),val,field==TEMP?custom.unit():guide::unit(field));
        }
        print(25,99,top,title,tone(g.color));
        box(602,65,181,45,13,track);
        center(692,94,outsideField?"<  Outside":rangeBack==0?"<  Overview":rangeBack==2?"<  Trend":"<  Readings",nav,text);
        for(int j=0;j<info.count;j++){
            int x=16+(j%2)*389,y=125+(j/2)*65;
            const auto &e=info.row[j];Color c=tone(e.color);
            box(x,y,379,56,14,card);disk(x+24,y+28,5,c);
            const char *fr[]={"Below 50","50 to <64.4","64.4–75.2","Over 75.2 to <86","86 to <95","95+"};
            print(x+44,y+35,custom.fahrenheit&&(field==TEMP||field==guide::WEATHER)?fr[j]:e.range,nav,c);
            right(x+360,y+35,e.label,body,text);
        }
        fill(25,326,750,1,border);
        print(25,359,info.note,body,text);
        print(25,390,info.note2,body,dim);
    }
    void outside(const Link &net) {
        const auto &o=net.out;const bool ous=outdoorUS();
        const bool t=o.hasTemp(),a=o.hasScale(ous);
        const bool station=a && o.scaleFeed(ous)==outdoors::Feed::Station;
        const char *blocked=ous?(o.details[0]?o.details:nullptr):(o.indiaNote[0]?o.indiaNote:nullptr);
        const char *state=!o.enabled?"Outdoor lookup disabled":net.direct?"Join home Wi-Fi to see outdoor data":
            !net.up?"Wi-Fi lost · last readings held":blocked&&!o.place[0]?blocked:!o.now?"Waiting for internet time":
            !o.place[0]?"Finding approximate location...":o.place;
        fit(22,93,state,title,text,521);
        right(778,91,o.automatic?"Approximate · IP":"Manual location",body,dim);
        char val[100];
        for(int j=0;j<2;j++){
            int x=16+j*389;
            auto g=j?(ous?o.airGrade():o.scaleGrade(false)):o.tempGrade();
            Color c=tone(g.color);bool has=j?a:t;
            int age=o.age(j?o.scaleTime(ous):o.weatherTime);
            box(x,111,379,183,18,card);
            print(x+21,145,j?(ous?"US AQI":"India AQI"):"Outdoor temp",nav,text);
            const char *src=j?(a?o.scaleSource(ous):(ous?"US scale":"India scale")):"Open-Meteo";
            right(x+358,144,src,small,dim);
            strcpy(val,"--");
            if(j&&a)snprintf(val,sizeof val,"%d",o.scaleValue(ous));
            if(!j&&t)snprintf(val,sizeof val,"%.1f",double(custom.displayTemp(o.temp)));
            print(x+19,221,val,gauge,c,-1,-1);
            if(!j)print(x+25+width(val,gauge,-1),196,custom.unit(),title,c);
            print(x+22,268,has?g.word:age>=0?"Expired":"Waiting",nav,c);
            if(has) {
                snprintf(val,sizeof val,"%d min ago",age);
                right(x+358,267,val,small,dim);
            }
        }
        if(net.direct || !o.enabled) {
            print(23,342,net.direct?"Choose home Wi-Fi in Settings to enable internet access.":"Add a key or enable modeled AQI in Outdoor Data > API Keys.",body,text);
            print(23,378,"The indoor monitor works offline.",body,dim);return;
        }
        if(a && station){
            fit(23,329,o.scaleStation(ous),nav,text,583);
            float km=o.scaleKm(ous);
            if(isfinite(km)){snprintf(val,sizeof val,"~%.1f km",double(km));right(774,329,val,nav,mint);}
            fit(23,359,o.scaleAgency(ous),small,dim,756);
            print(23,389,ous?"World Air Quality Index project · km from selected location":
                (o.scalePartial(ous)?"CPCB concentrations · PM only, not a full bulletin":
                 "CPCB concentrations · Indian breakpoints"),small,dim);
        } else {
            fit(23,329,a?(ous?"Open-Meteo · CAMS · modeled air quality":
                         "Open-Meteo · CAMS · modeled Indian AQI"):
                        "No current outdoor air reading",nav,text,748);
            const char *note=ous?(o.details[0]?o.details:"Weather and air data refresh independently."):
                (o.indiaNote[0]?o.indiaNote:"Weather and air data refresh independently.");
            fit(23,360,note,body,dim,752);
            print(23,390,"Tap a card for ranges. Outdoor scale follows the provider.",small,dim);
        }
        if(o.weatherNote[0])right(771,389,"Weather delayed",small,gold);
        else if(a&&station)right(771,389,"Tap a card for ranges",small,mint);
    }
    // Lightweight RGB565 primitives, using the original fonts and palette.
    void overviewRing(int cx,int cy,int radius,int n,int colorIndex,int stroke,int faceRadius,bool plus=false,bool ringUS=false) {
        const float indiaEnds[]={0,50,100,200,300,400,500};
        const float usEnds[]={0,50,100,150,200,300,500};
        const float *ends=ringUS?usEnds:indiaEnds;
        for(int j=0;j<6;++j) {
            float start=140+ends[j]*.52f,end=140+ends[j+1]*.52f;
            arc(cx,cy,radius,start+(j?2.7f:0),end-(j<5?2.7f:0),stroke,n<0?track:bands[j]);
        }
        if(n>=0) {
            float shown=plus?450.f:float(n>500?500:n);
            float a=(140+.52f*shown)*rad;
            float u=cx+cosf(a)*radius,v=cy+sinf(a)*radius;
            const float rr=stroke*.76f;
            disk(u,v,rr+3.f,bg);
            disk(u,v,rr+1.f,text);
            disk(u,v,rr-2.1f,tone(colorIndex));
        }
        face(cx,cy,n,colorIndex,faceRadius);
    }
    // Large packed glyphs are rendered into the existing RGB565 stage.
    // No new framebuffer, dynamic allocation or display timing change.
    static int largeWidth(const char *value,clocktype::Font f,int gap=0){
        int w=0;while(*value){w+=f.g[clocktype::index(*value++)].advance;if(*value)w+=gap;}return w;
    }
    void largeCenter(int cx,int baseline,const char *value,clocktype::Font f,Color c,int gap=0){
        int x=cx-largeWidth(value,f,gap)/2;
        while(*value){
            const auto &g=f.g[clocktype::index(*value++)];
            const uint8_t *p=f.data+g.offset;
            unsigned k=0;
            for(int j=0;j<g.h;++j)for(int i=0;i<g.w;++i,++k){
                int a=(k&1)?p[k>>1]&15:p[k>>1]>>4;
                if(a)dot(x+g.left+i,baseline+g.top+j,c,a*17);
            }
            x+=g.advance+gap;
        }
    }
    void clockCard(){
        const int x=16,y=mainTop,w=320,h=284,cx=176;
        box(x,y,w,h,20,card);
        if(clock.minute>=0){
            center(cx,y+48,clock.day,title,dim);
            largeCenter(cx,y+148,clock.digits,clocktype::desk,text,-3);
            center(cx,y+184,clock.period,title,mint);
            center(cx,y+244,clock.longDate,title,text);
        }else{
            center(cx,y+48,"Local time",title,dim);
            largeCenter(cx,y+148,"--:--",clocktype::desk,dim,-3);
            center(cx,y+207,timePrefs.manual?"Set manual time":options.wifi?"Waiting for internet time":"Wi-Fi off · set time",body,dim);
            center(cx,y+239,"Settings > Date & Time",nav,mint);
        }
        if(alertMask)center(cx,y+273,alertMask==3?"AQI + CO₂ alert":alertMask==1?"AQI alert":"CO₂ alert",small,gold);
    }
    // Use the established color categories, not independent alarm thresholds.
    // Red, purple and hazardous bands all qualify; Blue and missing do not.
    static bool warningColor(int c){return c>=guide::Red&&c<=guide::Rose;}
    unsigned indoorWarningMask(const View &v)const{
        if(!v.current)return 0;
        unsigned mask=0; // AQI uses a steady warning card; only sensor cards blink.
        for(int i=0;i<5;++i)if(warningColor(guide::reading(v.raw,metricIds[i],usa).color))mask|=2u<<i;
        return mask;
    }
    static constexpr Color warningCard=rgb(0xa51e32);
    static constexpr Time warningHalfPeriod=1000;
    static bool warningPhase(Time now){return (now/warningHalfPeriod)%2==0;}
    void overviewIndoor(const View &v,bool flashing){
        const int x=346,y=mainTop,w=outdoorVisible()?214:438,h=284,cx=x+w/2;
        const int n=indoorScore(v),col=scoreColor(n);
        const Color c=flashing?text:tone(col);const bool plus=!usa&&n==SEVERE;
        box(x,y,w,h,18,flashing?warningCard:card);center(cx,y+32,"Indoor AQI",title,text);
        overviewRing(cx,y+98,w>300?61:52,n,col,9,w>300?31:27,plus,usa);
        char val[16]="--";if(n>=0)snprintf(val,sizeof val,"%d%s",n,plus?"+":"");
        if(largeWidth(val,clocktype::aqi,-1)<=w-18)largeCenter(cx,y+207,val,clocktype::aqi,c,-1);
        else center(cx,y+207,val,score,c,-2);
        const char *word=scoreWord(n,v);
        Font wf=width(word,title)<=w-18?title:nav;
        if(width(word,wf)<=w-18)center(cx,y+232,word,wf,n<0?gold:c);
        else fit(x+9,y+232,word,wf,n<0?gold:c,w-18);
        center(cx,y+266,v.samples>=55?(usa?"US · 1 min est.":"India · 1 min est."):(usa?"US · estimate":"India · estimate"),small,flashing?text:dim);
    }
    struct MetricPosition {
        bool valid=false;
        int count=0,band=0;
        float progress=0;
    };
    MetricPosition metricPosition(int id,float raw)const {
        MetricPosition p;
        if(id<0||id>=FIELDS)return p;
        Values values;values[id]=raw;
        auto rating=guide::reading(values,id,usa);
        if(rating.color==guide::Missing)return p;
        float edges[7]={0,50,100,200,300,400,500};
        float value=raw;p.count=6;
        if(id==PM25||id==PM10){
            value=float(usa?usSubIndex(raw,id==PM25):subIndex(raw,id==PM25));
            if(usa){
                const float e[]={0,50,100,150,200,300,500};memcpy(edges,e,sizeof e);
            }else if(value>=SEVERE){
                // Existing Indian indoor AQI displays 401+; the position
                // can still advance through the severe concentration band.
                value=float(cpcbSub(raw,id==PM25?0:1));
            }
            p.band=rating.color;
        }else if(id==CO2){
            p.count=3;const float e[]={400,800,1500,3000};memcpy(edges,e,sizeof e);
            p.band=rating.color==guide::Green?0:rating.color==guide::Yellow?1:2;
        }else if(id==TEMP){
            p.count=5;const float e[]={0,18,24,30,35,45};memcpy(edges,e,sizeof e);
            p.band=rating.color==guide::Blue?0:rating.color==guide::Green?1:rating.color==guide::Yellow?2:rating.color==guide::Orange?3:4;
            value=roundf(raw*10.f)/10.f;
        }else if(id==RH){
            p.count=5;const float e[]={0,30,50,60,80,100};memcpy(edges,e,sizeof e);
            value=roundf(raw*10.f)/10.f;
            p.band=rating.color==guide::Green?1:rating.color==guide::Yellow?(value<30?0:2):rating.color==guide::Orange?3:4;
        }else return MetricPosition{};
        if(!isfinite(value)||p.band<0||p.band>=p.count)return MetricPosition{};
        p.valid=true;
        p.progress=fmaxf(0.f,fminf(1.f,(value-edges[p.band])/(edges[p.band+1]-edges[p.band])));
        return p;
    }
    void metricScale(int x,int y,int w,int id,float raw) {
        // Indicator colors are visual severity cues. PM uses the selected
        // indoor AQI categories, the others use their own reading bands.
        const Color g=rgb(0x50d68a),ye=rgb(0xf2cc54),og=rgb(0xf39b49),r=rgb(0xf06565),rd=rgb(0xa63142),dr=rgb(0x792e3a),bl=rgb(0x5da9eb);
        Color colors[6]={g,ye,og,r,rd,dr};
        if(id==CO2){colors[0]=g;colors[1]=ye;colors[2]=r;}
        else if(id==TEMP){colors[0]=bl;colors[1]=g;colors[2]=ye;colors[3]=og;colors[4]=r;}
        else if(id==RH){colors[0]=ye;colors[1]=g;colors[2]=ye;colors[3]=og;colors[4]=r;}
        auto p=metricPosition(id,raw);
        if(!p.valid){fill(x,y,w,8,track);return;}
        // Each range gets equal visual width. The marker advances within
        // its category; it is not a linear concentration axis.
        for(int i=0;i<p.count;i++){
            int a=x+(w*i)/p.count,b=x+(w*(i+1))/p.count;
            fill(a,y,b-a,8,colors[i]);
        }
        int a=x+(w*p.band)/p.count,b=x+(w*(p.band+1))/p.count;
        int cx=hi(x+3,lo(x+w-4,a+int((b-a-1)*p.progress)));
        disk(cx,y+4,8,bg);disk(cx,y+4,6,text);disk(cx,y+4,3.5,colors[p.band]);
    }
    void overviewMetric(const View &v,int id,int x,int y,int w,int h,bool compact,bool flashing=false) {
        box(x,y,w,h,13,flashing?warningCard:card);
        const auto grade=guide::reading(v.raw,id,usa);
        const Color c=flashing?text:tone(grade.color);
        const Color secondary=flashing?text:dim;
        const char *name=id==TEMP?"Temp":guide::name(id);
        const char *unit=id==TEMP?custom.unit():guide::unit(id);
        float raw=id==TEMP?custom.displayTemp(v.raw[id]):v.raw[id];
        bool fractional=id==TEMP || (id<=PM10 && isfinite(raw) && raw<100.f);
        char value[24];format(value,sizeof value,raw,fractional);
        if(compact) {
            const int mid=x+w/2;
            center(mid,y+22,name,nav,secondary);
            Font valFont=width(value,number,-1)<=w-16?number:nav;
            center(mid,y+58,value,valFont,c,-1);
            center(mid,y+77,unit,small,secondary);
            metricScale(x+13,y+91,w-26,id,v.raw[id]);
        } else {
            print(x+12,y+23,name,nav,dim);
            const char *word=id==PM1?"":grade.word;
            if(word[0] && 12+width(name,nav)+8+width(word,small)<=w-10)
                right(x+w-11,y+22,word,small,c);
            Font valFont=width(value,number,-1)+width(unit,small)+32<=w?number:nav;
            print(x+12,y+h-14,value,valFont,c,-1);
            right(x+w-11,y+h-14,unit,small,dim);
        }
    }
    void overviewOutside(const Link &net){
        const auto &o=net.out;const bool ous=outdoorUS();
        const int x=570,y=mainTop,w=214,h=284,cx=677;
        const bool fresh=outdoorOnline&&o.hasScale(ous);
        const bool show=!net.direct&&o.enabled&&o.scaleValue(ous)>=0&&(fresh||hold.wide||outdoorGrace);
        const int n=show?o.scaleValue(ous):-1,col=n<0?-1:(ous?guide::outsideAQI(n).color:band(n));
        const Color c=tone(col);
        box(x,y,w,h,18,card);center(cx,y+32,ous?"Outdoor US AQI":"Outdoor India AQI",nav,text);right(x+w-10,y+29,">",nav,dim);
        overviewRing(cx,y+98,52,n,col,9,27,!ous&&n>=401,ous);
        char val[16]="--";if(n>=0)snprintf(val,sizeof val,"%d%s",n,!ous&&n>=401&&n==401?"+":"");
        if(largeWidth(val,clocktype::aqi,-1)<=w-18)largeCenter(cx,y+207,val,clocktype::aqi,c,-1);
        else center(cx,y+207,val,gauge,c,-1);
        const char *word=n<0?"Waiting":ous?guide::outsideAQI(n).word:label(n);
        center(cx,y+232,word,width(word,nav)<=w-18?nav:small,n<0?gold:c);
        fill(x+14,y+240,w-28,1,border);
        const bool hasTemp=!net.direct&&o.hasTemp();
        char temp[20];if(hasTemp)snprintf(temp,sizeof temp,"%.0f%s",double(custom.displayTemp(o.temp)),custom.unit());else snprintf(temp,sizeof temp,"--%s",custom.unit());
        right(x+w-14,y+263,temp,title,hasTemp?tone(guide::temperature(o.temp,true).color):dim);
        const char *place=net.direct?"Wi-Fi needed":!o.enabled?"Disabled":o.place[0]?o.place:"Waiting";
        fit(x+14,y+260,place,small,dim,w-36-width(temp,title));
        char foot[52];const char *source=o.scaleFeed(ous)==outdoors::Feed::Station?
            (ous?"WAQI":o.scalePartial(false)?"CPCB PM":"CPCB"):o.scaleFeed(ous)==outdoors::Feed::Model?"CAMS estimate":"Source";
        if(show&&fresh){
            const int age=o.age(o.scaleTime(ous));
            if(age>=0)snprintf(foot,sizeof foot,"%s · %d min ago",source,age);
            else snprintf(foot,sizeof foot,"%s",source);
        }else if(show)snprintf(foot,sizeof foot,"Held · %s",source);
        else snprintf(foot,sizeof foot,"%s",net.direct?"Join home Wi-Fi":!o.enabled?"Outdoor disabled":"Waiting for AQI");
        if(width(foot,small)<=w-12)center(cx,y+278,foot,small,dim);
        else fit(x+6,y+278,foot,small,dim,w-12);
    }
    void duo(const View &v,const Link &net,Time now){
        const unsigned flashing=warningPhase(now)?indoorWarningMask(v):0;
        clockCard();overviewIndoor(v,v.current&&warningColor(scoreColor(indoorScore(v))));if(outdoorVisible())overviewOutside(net);
        for(int i=0;i<5;++i)overviewMetric(v,metricIds[i],16+i*155,metricY,148,metricH,true,flashing&(2u<<i));
    }
    void chart(const History &h,Time now) {
        box(16,60,768,344,22,card);
        const char *titles[]={"PM2.5","PM10","CO₂"};Color cols[]={mint,blue,lilac};
        Color c=series<3?cols[series]:mint;
        char cap[64];snprintf(cap,sizeof cap,"%s · Last 24 hours",guide::name(graphIds[series]));fit(38,106,cap,title,text,316);
        for(int i=0;i<3;i++){
            int x=365+137*i;
            if(i==series) box(x,77,125,44,13,mix(card,c,39));
            center(x+63,106,titles[i],nav,i==series?c:dim);
        }
        float top=series==2?500:10,low=0; int count=0;float vals[History::graphPoints];
        for(int i=0;i<History::graphPoints;++i){
            vals[i]=h.graphAt(now,i,series);
            if(series==3&&isfinite(vals[i]))vals[i]=custom.displayTemp(vals[i]+custom.offset());
            if(isfinite(vals[i])) {++count; if(vals[i]>top)top=vals[i];if(vals[i]<low)low=vals[i];}
        }
        float step=series==2?100.f:top<50?5.f:top<200?10.f:50.f;
        top=ceilf(top/(step*2))*step*2;low=floorf(low/(step*2))*step*2;
        char units[64];snprintf(units,sizeof units,"5 min bins · %s",series==3?custom.unit():guide::unit(graphIds[series]));print(38,151,units,body,dim);
        for(int i=0;i<=2;i++){
            char s[15];format(s,sizeof s,low+(top-low)*(2-i)/2);
            right(95,189+79*i,s,small,dim);fill(110,183+79*i,643,1,track);
        }
        float prev=0,px=0;bool joined=false;
        for(int j=0;j<History::graphPoints;j++){
            if(!isfinite(vals[j])) {joined=false; continue;}
            float x=110+642.f*j/(History::graphPoints-1),y=341-158*(vals[j]-low)/(top-low);
            if(joined) line(px,prev,x,y,3,c);
            else disk(x,y,2.5,c);
            prev=y;px=x;joined=true;
        }
        if(count){disk(px,prev,5,c);disk(px,prev,2,card);}
        else {
            box(169,236,528,51,13,strip);
            center(433,268,h.slots?"Waiting for a minute of readings":"History memory unavailable",nav,dim);
        }
        print(110,380,"24 h ago",small,dim);
        center(432,380,"12 h ago",small,dim);right(755,380,"Now",small,dim);
        control(530,416,254,49,"Reading ranges");
    }
    int spots(Spot *o, int cap) const {
        int n=0;
        auto add=[&](int x,int y,int w,int h,const char *label,int act,char ch){
            if(n<cap) o[n++]={x,y,w,h,label,act,ch};
        };
        const int w=68,h=44,g=6,y0=196;
        const char *r0=symbols?"1234567890":"qwertyuiop";
        const char *r1=symbols?"-/:;()$&@\"":"asdfghjkl";
        const char *r2=symbols?(secretEditor()?".,?!'+=_#":".,?!'+=*#"):"zxcvbnm";
        int count=10,total=count*w+(count-1)*g,x=(800-total)/2;
        for(int i=0;i<count;i++) add(x+i*(w+g),y0,w,h,nullptr,ACT_CHAR,r0[i]);
        count=9;total=count*w+(count-1)*g;x=(800-total)/2;
        for(int i=0;i<count;i++) add(x+i*(w+g),y0+50,w,h,nullptr,ACT_CHAR,r1[i]);
        count=symbols?9:7;
        int side=symbols?0:100;
        total=side+(side?g:0)+count*w+(count-1)*g+g+100;
        x=(800-total)/2;
        if(!symbols) add(x,y0+100,100,h,"Aa",ACT_SHIFT,0);
        int lx=x+(symbols?0:106);
        for(int i=0;i<count;i++) add(lx+i*(w+g),y0+100,w,h,nullptr,ACT_CHAR,r2[i]);
        add(lx+count*(w+g),y0+100,100,h,"Del",ACT_BACK,0);
        add(40,y0+150,120,h,symbols?"ABC":"123",ACT_MODE,0);
        add(168,y0+150,430,h,"space",ACT_SPACE,0);
        add(606,y0+150,154,h,netUi==3?"Save":"Join",ACT_JOIN,0);
        return n;
    }
    void chooseButton() {
        box(42,352,248,40,12,strip);
        center(166,378,"Choose Wi-Fi",nav,text);
    }
    void webButton(const Link &net) {
        box(430,352,300,40,12,strip);
        center(580,378,net.webKey[0]?"Change web password":"Set web password",nav,text);
    }
    void bars(int x,int y,int rssi) {
        int level=rssi>-55?4:rssi>-67?3:rssi>-78?2:1;
        for(int i=0;i<4;i++) {
            int hgt=5+i*4;
            fill(x+i*8,y-hgt,5,hgt,i<level?mint:track);
        }
    }
    bool tapWifi(int x,int y,Link *link) {
        if(netUi==1) {
            if(x>=612 && x<768 && y>=68 && y<112) {askScan=true;return true;}
            if(y>=368 && y<404 && x>=28 && x<220) {netUi=4;return true;}
            if(link && y>=368 && y<404 && x>=520 && x<760 && link->foundCount>netTop+5) {netTop+=5;return true;}
            if(y>=128 && y<128+5*46) {
                int i=(y-128)/46;
                if(y-128-i*46>=40 || !link) return false;
                int idx=netTop+i;
                if(idx<0 || idx>=link->foundCount) return false;
                snprintf(target,sizeof target,"%s",link->found[idx].name);
                draft[0]=0;shift=false;symbols=false;reveal=false;
                if(!link->found[idx].secure) {askJoin=true;netUi=0;return true;}
                netUi=2;return true;
            }
            return false;
        }
        if(x>=28 && x<200 && y>=66 && y<108) {
            netUi=netUi==3?5:1;draft[0]=0;return true;
        }
        if(x>=676 && x<772 && y>=124 && y<172) {reveal=!reveal;return true;}
        Spot key[40];
        int n=spots(key,40);
        for(int i=0;i<n;i++) {
            const Spot &k=key[i];
            if(x<k.x || y<k.y || x>=k.x+k.w || y>=k.y+k.h) continue;
            if(k.act==ACT_SHIFT) {shift=!shift;return true;}
            if(k.act==ACT_MODE) {symbols=!symbols;shift=false;return true;}
            if(k.act==ACT_BACK) {int nch=strlen(draft); if(nch) draft[nch-1]=0; return true;}
            if(k.act==ACT_JOIN) {
                if(netUi==3) {
                    if(strlen(draft)<4 || strlen(draft)>32) return true;
                    askWeb=true;netUi=5;return true;
                }
                askJoin=true;netUi=0;return true;
            }
            if((k.act==ACT_CHAR || k.act==ACT_SPACE) && strlen(draft)<63) {
                char ch=k.act==ACT_SPACE?' ':k.ch;
                if(shift && ch>='a' && ch<='z') {ch=char(ch-'a'+'A'); shift=false;}
                int nch=strlen(draft); draft[nch]=ch; draft[nch+1]=0;
                return true;
            }
            return true;
        }
        return false;
    }
    void drawWifi(const Link &net) {
        box(16,60,768,344,22,card);
        if(netUi==1) {
            print(36,98,"Choose a network",title,text);
            box(612,70,156,40,12,net.scanning?track:strip);
            center(690,96,net.scanning?"Searching":"Refresh",nav,net.scanning?dim:text);
            if(!net.foundCount) center(400,230,net.scanning?"Looking for 2.4 GHz networks":"No networks yet. Tap Refresh.",nav,dim);
            for(int i=0;i<5;i++) {
                int idx=netTop+i; if(idx>=net.foundCount) break;
                int y=128+i*46;
                box(28,y,744,40,12,strip);
                fit(44,y+27,net.found[idx].name,nav,text,500);
                if(net.found[idx].secure) right(660,y+26,"Lock",small,dim);
                bars(700,y+30,net.found[idx].rssi);
            }
            box(28,368,180,32,10,strip);
            center(118,390,net.direct?"Hotspot":"Cancel",nav,text);
            if(net.foundCount>netTop+5) {
                box(560,368,200,32,10,strip);
                center(660,390,"More",nav,text);
            }
            return;
        }
        box(28,68,172,40,12,strip);
        center(114,94,netUi==3?"Back":"Networks",nav,text);
        fit(214,94,netUi==3?"Web password":target,title,text,540);
        box(28,124,636,48,12,strip);
        char shown[65];
        if(!draft[0]) snprintf(shown,sizeof shown,"%s",netUi==3?"4 or more characters":"Password");
        else if(reveal) snprintf(shown,sizeof shown,"%s",draft);
        else {int n=strlen(draft); if(n>60) n=60; for(int i=0;i<n;i++) shown[i]='*'; shown[n]=0;}
        fit(44,155,shown,nav,draft[0]?text:dim,600);
        box(676,124,96,48,12,strip);
        center(724,155,reveal?"Hide":"Show",nav,text);
        Spot key[40];
        int n=spots(key,40);
        for(int i=0;i<n;i++) {
            bool on=key[i].act==ACT_JOIN || (key[i].act==ACT_SHIFT && shift);
            box(key[i].x,key[i].y,key[i].w,key[i].h,10,on?mint:strip);
            char tmp[2]={key[i].ch,0};
            if(shift && tmp[0]>='a' && tmp[0]<='z') tmp[0]=char(tmp[0]-'a'+'A');
            const char *label=key[i].label?key[i].label:tmp;
            center(key[i].x+key[i].w/2,key[i].y+29,label,nav,on?dark:text);
        }
    }
    void connect(const Link &net) {
        if(netUi>=1&&netUi<=3){drawWifi(net);return;}
        if(netUi==4||netUi==5){
            const bool wifi=netUi==4;
            control(22,64,170,42,"< Connectivity");
            print(208,94,wifi?"Wi-Fi network":"Local web server",title,text);
            box(16,116,768,280,17,card);
            auto row=[&](int y,const char *key,const char *value,Color c){
                print(38,y,key,body,dim);fit(247,y,value,title,c,512);
            };
            if(wifi){
                row(160,"Network",!options.wifi?(net.savedName[0]?net.savedName:"None saved"):net.direct?(net.apName[0]?net.apName:"Direct Wi-Fi"):net.savedName,text);
                row(209,"Status",!options.wifi?"Wi-Fi off":net.up?"Connected":net.direct?"Hotspot not ready":"Joining network",net.up?mint:gold);
                if(options.wifi&&net.direct)row(258,"Wi-Fi password",net.apKey[0]?net.apKey:"Unavailable",mint);
                else row(258,"Connection","2.4 GHz home Wi-Fi",dim);
                print(38,306,!options.wifi?"Enable Wi-Fi to choose a network. Saved credentials are retained.":net.direct?"Choose home Wi-Fi for outdoor data.":"Choose a different network if needed.",body,dim);
                if(options.wifi)chooseButton();
                if(net.savedName[0])control(310,352,180,40,"Forget");
            }else{
                row(160,"Open in browser",!options.web?"Server off":!options.wifi?"Wi-Fi off":net.up?net.url:"Waiting for network",mint);
                row(209,"Username","air",text);
                row(258,"Web password",net.webKey[0]?"Configured":"Not set",net.webKey[0]?text:gold);
                char url[104];snprintf(url,sizeof url,"Also at http://%s.local/",settings::HOST);
                print(38,307,net.mdns?url:"Connect to the same network as the monitor.",small,dim);
                webButton(net);
            }
            return;
        }
        settingHead("Connectivity",optionsError?"Save failed":nullptr);
        const char *labels[]={"Wi-Fi","Local web server","Apple Home"};
        char wifi[80];snprintf(wifi,sizeof wifi,"%s · %s",!options.wifi?"Off":net.up?"Connected":"On",net.savedName[0]?net.savedName:net.direct&&options.wifi?"Choose network":"No saved network");
        const char *home=!options.matter?"Off":!options.wifi?"On · Wi-Fi off":net.home.state==roomhome::State::Paired?"On · Paired":"On · Matter setup";
        const char *details[]={wifi,!options.web?"Off":!options.wifi?"On · Wi-Fi off":net.up?net.url:"On · Waiting for network",home};
        Color colors[]={blue,mint,lilac};
        bool toggles[]={options.wifi,options.web,options.matter};
        for(int i=0;i<3;++i){
            int y=116+i*109,cx=57,cy=y+43;Color c=colors[i];
            box(16,y,768,99,17,card);disk(cx,cy,23,mix(strip,c,34));
            if(i==0)signal(cx,cy,c);else if(i==1){box(43,cy-11,28,20,3,c);fill(47,cy-7,20,12,card);fill(53,cy+12,8,3,c);}else homeIcon(cx,cy,c);
            print(95,y+36,labels[i],title,text);fit(95,y+65,details[i],small,dim,420);
            control(530,y+24,132,45,i==2?"Open":"Manage");
            switchPill(696,y+30,toggles[i]);
        }
    }
    void appleHome(const roomhome::Panel &p) {
        using S=roomhome::State;
        const bool show=p.state==S::Open;
        const bool linked=p.state==S::Paired;
        box(16,60,768,344,22,card);
        control(24,62,170,32,"< Connectivity");
        if(show && p.qr[0]) {
            // At least four white modules on every side of the code.
            int n=roomqr_getSize(p.qr), module=262/(n+8);
            const int side=(n+8)*module, x=188-side/2, y=231-side/2;
            box(x-6,y-6,side+12,side+12,14,rgb(0xffffff));
            for(int j=0;j<n;j++) for(int i=0;i<n;i++)
                if(roomqr_getModule(p.qr,i,j))
                    fill(x+(4+i)*module,y+(4+j)*module,module,module,0);
        } else {
            box(49,93,273,277,22,strip);
            Color accent=linked ? mint : show ? blue : gold;
            disk(185,209,78,mix(strip,accent,31));
            line(137,202,185,159,8,accent);line(185,159,233,202,8,accent);
            line(148,196,148,248,7,accent);line(222,196,222,248,7,accent);
            line(148,248,222,248,7,accent);
            if(linked) {
                line(170,220,181,231,6,accent);line(181,231,202,206,6,accent);
            } else signal(185,218,accent);
            center(185,338,"Matter over Wi-Fi",nav,accent);
        }
        int x=366;
        print(x,109,"Apple Home",title,text);
        fill(x,129,377,1,border);
        if(show) {
            print(x,170,"1   Open Home on your iPhone.",body,text);
            print(x,207,"2   Tap + and Add Accessory.",body,text);
            print(x,244,p.qr[0]?"3   Scan this QR code.":"3   Choose manual entry.",body,text);
            if(p.digits[0]) {
                char code[22];
                snprintf(code,sizeof code,"%.4s  %.3s  %.4s",p.digits,p.digits+4,p.digits+7);
                print(x,294,"Private setup code",small,dim);
                print(x,340,code,number,mint,-1,-1);
            } else print(x,319,"Scan to pair",title,mint);
            print(x,378,"Tap Connectivity to go back.",small,dim);
        } else if(linked) {
            print(x,168,"Old pairing saved",title,gold);
            print(x,214,"Apple Home can forget this",body,text);
            print(x,246,"monitor and still leave it here.",body,text);
            box(366,312,359,60,14,mint);
            center(546,349,"Pair again",nav,dark);
            print(x,392,"Clears the pairing and restarts.",small,dim);
        } else if(p.state==S::Standby) {
            print(x,185,"Ready to pair",title,mint);
            print(x,230,"Keep your phone on the same",body,text);
            print(x,259,"network as the monitor.",body,text);
            box(366,312,359,60,14,mint);
            center(546,349,"Show pairing code",nav,dark);
        } else {
            const bool error=p.state==S::Failed;
            const char *name=error?"Matter unavailable":p.state==S::Busy?"Pairing in progress":
                             p.ipv6Missing?"Waiting for IPv6":"Starting Matter...";
            print(x,193,name,title,error||p.ipv6Missing?gold:mint);
            print(x,245,error?"Check the Serial Monitor log.":p.ipv6Missing?"Local IPv6 is required.":
                  "Keep the monitor powered.",body,text);
            print(x,287,"Your web dashboard stays on.",body,dim);
            print(x,370,"Tap Connectivity to go back.",small,dim);
        }
    }
    static const char *onOff(bool on){return on?"On":"Off";}
    void control(int x,int y,int w,int h,const char *label,bool selected=false){
        box(x,y,w,h,12,selected?mint:track);
        center(x+w/2,y+h/2+6,label,nav,selected?dark:text);
    }
    void switchPill(int x,int y,bool on){
        box(x,y,66,32,16,on?mint:track);
        disk(x+(on?49:17),y+16,11,on?dark:dim);
    }
    void settingHead(const char *titleText,const char *rightText=nullptr) {
        control(22,64,126,42,"< Back");
        print(166,94,titleText,title,text);
        if(rightText)right(775,92,rightText,small,dim);
    }
    static constexpr SettingsPane categories[]={SettingsPane::DisplayGroup,SettingsPane::Connectivity,SettingsPane::AirGroup,SettingsPane::OutdoorGroup,SettingsPane::DateTime,SettingsPane::DeviceGroup};
    void categoryIcon(int i,int cx,int cy,Color c){
        if(i==0){disk(cx,cy,11,c);for(int k=0;k<8;k++){float dx=cosf(45*k*rad),dy=sinf(45*k*rad);line(cx+15*dx,cy+15*dy,cx+20*dx,cy+20*dy,3,c);}}
        else if(i==1)signal(cx,cy,c);
        else if(i==2)wind(cx,cy,c);
        else if(i==3){arc(cx,cy,19,0,360,2.5,c);arc(cx,cy,10,0,360,2,c);line(cx-19,cy,cx+19,cy,2,c);line(cx,cy-19,cx,cy+19,2,c);}
        else if(i==4){arc(cx,cy,18,0,360,3,c);line(cx,cy,cx,cy-11,3,c);line(cx,cy,cx+9,cy+5,3,c);}
        else gearIcon(cx,cy,c);
    }
    void settingsMenu(const Link &net){
        print(22,87,"Settings",title,text);
        const char *labels[]={"Display","Connectivity","Air Quality","Outdoor Data","Date & Time","Device"};
        const char *details[]={"Brightness · Night",options.wifi?"Wi-Fi on":"Wi-Fi off",usa?"US AQI · Alerts":"India AQI · Alerts",
          !options.wifi?"Wi-Fi off":outdoorEnabled()?"Location · API keys":"Indoor only",timePrefs.manual?"Manual time":"Automatic time","System · About"};
        Color accents[]={mint,blue,mint,lilac,gold,dim};
        for(int i=0;i<6;i++){
            int x=16+(i%3)*260,y=104+(i/3)*174,cx=x+124;
            box(x,y,248,162,18,card);disk(cx,y+45,28,mix(strip,accents[i],32));categoryIcon(i,cx,y+45,accents[i]);
            center(cx,y+102,labels[i],title,text);center(cx,y+133,details[i],small,dim);
        }
    }
    bool groupPane()const{return pane==SettingsPane::DisplayGroup||pane==SettingsPane::AirGroup||pane==SettingsPane::OutdoorGroup||pane==SettingsPane::DeviceGroup;}
    void groupScreen(){
        const char *heading=pane==SettingsPane::DisplayGroup?"Display":pane==SettingsPane::AirGroup?"Air Quality":pane==SettingsPane::OutdoorGroup?"Outdoor Data":"Device";
        settingHead(heading,optionsError?"Save failed":nullptr);
        const char *labels[5]={},*details[5]={};
        if(pane==SettingsPane::DisplayGroup){
            labels[0]="Brightness & sleep";details[0]="Brightness, screen timeout, bedside clock";
            labels[1]="Night schedule";details[1]="Scheduled dimming or screen off";
            labels[2]="Startup & personalization";details[2]="Startup artwork and splash duration";
        }else if(pane==SettingsPane::AirGroup){
            labels[0]="Measurements";details[0]="AQI scale, temperature unit and calibration";
            labels[1]="Indoor alerts";details[1]="AQI and CO₂ thresholds";
            labels[2]="All readings";details[2]="All nine sensor values and ranges";
        }else if(pane==SettingsPane::OutdoorGroup){
            labels[0]="API keys & Open-Meteo";details[0]="WAQI, data.gov.in, modeled estimates";
            labels[1]="Location & stations";details[1]="City, location, station and refresh";
            labels[2]="Outdoor details";details[2]=!options.wifi?"Turn Wi-Fi on first":outdoorEnabled()?"Station and air quality":"Configure an outdoor provider first";
        }else{
            labels[0]="System information";details[0]="Firmware, uptime, memory and restart";
            labels[1]="Personalization";details[1]="Device name and startup artwork";
            labels[2]="About";details[2]="Creator, version and hardware";
            labels[3]="Settings PIN";details[3]="Change password for touchscreen Settings";
            labels[4]="Reset monitor settings";details[4]="Clear local preferences and saved keys";
        }
        const bool device=pane==SettingsPane::DeviceGroup;
        const int row=device?68:82, height=device?62:74;
        for(int i=0;i<5&&labels[i];i++){
            int y=116+i*row;box(16,y,768,height,14,card);
            print(36,y+(device?26:31),labels[i],title,text);fit(36,y+(device?48:55),details[i],small,dim,670);right(757,y+height/2+5,">",title,mint);
        }
    }
    bool tapGroup(int x,int y){
        if(x>=22&&x<148&&y>=64&&y<106){openSettings();return true;}
        const bool device=pane==SettingsPane::DeviceGroup;
        const int row=device?68:82,height=device?62:74;
        if(x<16||x>=784||y<116||y>=116+(device?5:4)*row||(y-116)%row>=height)return false;
        int i=(y-116)/row;
        if(pane==SettingsPane::DisplayGroup){
            if(i==0)openSettings(SettingsPane::Display);else if(i==1)openSettings(SettingsPane::Schedule);else if(i==2){personalParent=SettingsPane::DisplayGroup;openSettings(SettingsPane::Personalization);}else return false;
        }else if(pane==SettingsPane::AirGroup){
            if(i==0)openSettings(SettingsPane::Measurements);else if(i==1)openSettings(SettingsPane::Alerts);else if(i==2){goHome();page=1;}else return false;
        }else if(pane==SettingsPane::OutdoorGroup){
            if(i==0)openSettings(SettingsPane::ApiKeys);else if(i==1)openSettings(SettingsPane::Location);else if(i==2){if(outdoorVisible()){goHome();page=5;}else openSettings(options.wifi?SettingsPane::ApiKeys:SettingsPane::Connectivity);}else return false;
        }else{
            if(i==0)openSettings(SettingsPane::Device);else if(i==1){personalParent=SettingsPane::DeviceGroup;openSettings(SettingsPane::Personalization);}else if(i==2)openSettings(SettingsPane::About);else if(i==3)openSettings(SettingsPane::ChangePin);else if(i==4)openSettings(SettingsPane::Reset);
        }
        return true;
    }
    void pinScreen(bool changing){
        center(400,86,changing?(pinStage?"Confirm new PIN":"Change settings PIN"):"Unlock settings",title,text);
        if(changing)control(22,64,126,42,"< Back");
        const char *help=pinMessage[0]?pinMessage:changing?"Enter a new four-digit PIN.":"Enter your four-digit settings PIN.";
        center(400,117,help,nav,pinMessage[0]?gold:dim);
        box(220,132,360,58,12,card);
        for(int i=0;i<4;++i){int x=319+54*i;disk(x,161,8,i<int(strlen(pinInput))?mint:track);}
        const char *keys[]={"1","2","3","4","5","6","7","8","9","Clear","0","Enter"};
        for(int i=0;i<12;i++)control(220+(i%3)*122,202+(i/3)*63,116,56,keys[i],i==11);
    }
    bool tapPin(int x,int y,bool changing){
        if(changing&&x>=22&&x<148&&y>=64&&y<106){backSettings();return true;}
        if(x<220||x>=580||y<202||y>=447||(x-220)%122>=116||(y-202)%63>=56)return false;
        const int k=((y-202)/63)*3+(x-220)/122;
        if(k==9){memset(pinInput,0,sizeof pinInput);pinMessage="";return true;}
        if(k==11){
            if(!validPin(pinInput)){pinMessage="Enter all four digits.";return true;}
            if(!changing){
                if(strcmp(pinInput,settingsPin)){pinMessage="Incorrect PIN. Try again.";memset(pinInput,0,sizeof pinInput);return true;}
                page=3;settingsUnlocked=true;openSettings(pinDestination);return true;
            }
            if(!pinStage){memcpy(pinNew,pinInput,sizeof pinNew);pinStage=1;pinMessage="";}
            else if(strcmp(pinNew,pinInput)){pinStage=0;memset(pinNew,0,sizeof pinNew);pinMessage="PINs did not match. Try again.";}
            else {pinDirty=true;pinMessage="Saving PIN...";}
            memset(pinInput,0,sizeof pinInput);return true;
        }
        if(k>=0&&k<=10&&strlen(pinInput)<4){size_t n=strlen(pinInput);pinInput[n]=k==10?'0':char('1'+k);pinInput[n+1]=0;pinMessage="";return true;}
        return false;
    }
    void clockFormatScreen(){
        settingHead("Clock format",optionsError?"Save failed":nullptr);
        box(16,116,768,90,15,card);print(34,168,"Time display",title,text);
        control(380,136,180,48,"12-hour",!options.clock24);control(574,136,180,48,"24-hour",options.clock24);
        box(16,222,768,119,15,card);print(34,262,"UTC offset",title,text);
        int n=options.utcMinutes,absn=n<0?-n:n;char offset[32];snprintf(offset,sizeof offset,"UTC%s%02d:%02d",n<0?"-":"+",absn/60,absn%60);
        control(329,271,90,49,"-15 m");center(540,304,offset,title,mint);control(666,271,90,49,"+15 m");
        center(400,383,"Fixed local offset · adjust manually for daylight saving.",body,dim);
    }
    void resetScreen(){
        settingHead("Reset monitor settings");
        box(16,116,768,204,18,card);center(400,165,resetConfirm?"Confirm reset?":"Restore default monitor settings",title,gold);
        center(400,210,"Clears Wi-Fi, web and API keys, settings and PIN.",body,text);
        center(400,249,"Restart in offline mode. Apple Home pairing is separate.",body,dim);
        control(16,340,379,58,"Cancel");control(405,340,379,58,resetConfirm?"Confirm reset":"Reset settings",resetConfirm);
    }
    void displaySettings() {
        settingHead("Display","Software dimming");
        box(16,116,768,93,16,card);
        print(36,145,"Normal brightness",nav,text);
        char val[16];snprintf(val,sizeof val,"%u%%",unsigned(prefs.brightness));
        right(760,145,val,title,mint);
        fill(60,172,680,8,track);
        fill(60,172,680*(prefs.brightness-10)/90,8,mint);
        for(int i=0;i<10;++i)disk(60+680*i/9,176,4,i*10+10<=prefs.brightness?mint:dim);
        disk(60+680*(prefs.brightness-10)/90,176,11,mint);
        print(36,198,"Tap the bar · 10–100%",small,dim);
        box(16,219,768,95,16,card);
        print(36,247,"Switch screen off after inactivity",nav,text);
        const uint8_t opts[]={0,1,5,15};const char *labels[]={"Never","1 min","5 min","15 min"};
        for(int i=0;i<4;++i)control(36+185*i,260,170,42,labels[i],prefs.timeout==opts[i]);
        control(16,324,379,49,"Screen off now");
        control(405,324,379,49,"Bedside clock now");
        center(400,399,touchAvailable?"Touch to wake · Monitoring continues.":"Touch unavailable · Screen-off and clock disabled.",small,dim);
    }
    void scheduleSettings(){
        using namespace panelprefs;
        settingHead("Night schedule",clock.minute>=0?(timePrefs.manual?"Manual time":"Local time"):"Waiting for time");
        box(16,116,768,49,13,card);print(35,148,"Enable schedule",nav,text);
        if(clock.minute>=0){char now[10];timeLabel12(now,clock.minute,options.clock24);center(510,147,now,nav,mint);}
        switchPill(696,124,prefs.schedule);
        for(int j=0;j<2;++j){
            const int x=16+j*389;char t[10];timeLabel12(t,j?prefs.end:prefs.start,options.clock24);
            box(x,175,379,91,15,card);
            print(x+18,200,j?"End":"Start",nav,dim);center(x+222,202,t,title,text);
            const char *labels[]={"-1 h","-15 m","+15 m","+1 h"};
            for(int i=0;i<4;++i)control(x+12+i*89,215,83,42,labels[i]);
        }
        box(16,275,768,49,13,card);print(35,307,"Mode",nav,text);
        const char *modes[]={"Dim","Clock","Off"};
        for(int i=0;i<3;++i)control(294+i*156,280,148,39,modes[i],uint8_t(prefs.night)==i);
        box(16,333,768,39,12,card);
        print(35,360,"Night brightness (Dim / Clock)",body,text);
        char t[16];snprintf(t,sizeof t,"%u%%",unsigned(prefs.nightBrightness));
        control(520,333,65,38,"-");center(627,359,t,nav,mint);control(668,333,65,38,"+");
        const bool active=inSchedule(prefs,clock.minute);
        const char *status=!prefs.schedule?"Schedule off":prefs.start==prefs.end?"Same start/end: inactive":
            clock.minute<0?"Waiting for valid time":!active?"On · Outside scheduled hours":
            schedulePaused?"On · Paused after wake":"On · Within scheduled hours";
        print(24,400,status,small,active?mint:dim);
        if(prefs.schedule)control(587,377,197,32,"Apply now",active);
    }
    void alertSettings(const View &v) {
        settingHead("Indoor alerts","Visual + serial");
        for(int i=0;i<2;++i){
            int y=116+i*126;
            bool on=i?prefs.co2Alert:prefs.aqiAlert;
            bool active=alertMask&(1u<<i);
            box(16,y,768,116,16,card);
            print(36,y+33,i?"CO₂":"AQI (displayed scale)",title,active?gold:text);
            char reading[50];float val=i?v.raw[CO2]:float(indoorScore(v));
            if(v.current&&isfinite(val)&&val>=0)snprintf(reading,sizeof reading,"Now: %.0f%s%s",double(val),!i&&!usa&&int(val)==SEVERE?"+":"",i?" ppm":"");
            else snprintf(reading,sizeof reading,"Awaiting readings");
            print(36,y+65,active?"Alert active":on?"Monitoring":"Disabled",body,active?gold:dim);
            print(36,y+96,reading,small,dim);
            print(365,y+31,"Alert at or above",small,dim);
            char limit[24];snprintf(limit,sizeof limit,"%u%s",unsigned(i?prefs.co2Limit:prefs.aqiLimit),i?" ppm":"");
            control(365,y+46,60,50,"-");
            center(510,y+78,limit,title,on?mint:dim);
            control(595,y+46,60,50,"+");
            switchPill(696,y+13,on);
        }
        center(400,384,"15 s at or above limit · Clears with hysteresis.",small,dim);
        center(400,404,"Alerts do not switch on a sleeping display.",small,dim);
    }
    void deviceSettings(const Link &net,Time now) {
        settingHead("Device","14 MHz LCD target");
        control(22,64,126,42,"< Time");
        box(16,116,768,280,17,card);
        char uptime[40],rtc[50];unsigned long hrs=(unsigned long)(now/3600000);
        snprintf(uptime,sizeof uptime,"%lu h %lu min",hrs,(unsigned long)((now/60000)%60));
        snprintf(rtc,sizeof rtc,"%s %s · %s",clock.digits,clock.period,timePrefs.manual?"Manual":"Automatic");
        const char *keys[]={"Local clock","Uptime","Network","Touch controller","Display profile","Settings storage"};
        const char *values[]={clock.minute>=0?rtc:(timePrefs.manual?"Set manual time":"Waiting for time"),uptime,net.up?(net.direct?"Direct Wi-Fi":"Home Wi-Fi"):"Offline",
                             touchAvailable?"Detected":"Not detected",panelprefs::modeName(activeMode),prefsError?"Save failed · retry change":prefsStored?"Saved in flash":"Defaults · not yet changed"};
        for(int i=0;i<6;++i){
            int y=153+i*44;print(38,y,keys[i],body,dim);fit(336,y,values[i],nav,i==5&&prefsError?gold:text,425);
            if(i<5)fill(38,y+14,724,1,border);
        }
    }
    bool tapSettings(int x,int y,bool onLan,Link *link){
        using namespace panelprefs;
        if(pane==SettingsPane::Menu){
            if(x<16||x>=784||y<104||y>=440||(y-104)%174>=162||(x-16)%260>=248)return false;
            int n=((y-104)/174)*3+(x-16)/260;if(n>=6)return false;openSettings(categories[n]);return true;
        }
        if(groupPane())return tapGroup(x,y);
        if(pane==SettingsPane::ChangePin)return tapPin(x,y,true);
        if(pane==SettingsPane::ClockFormat){
            if(x>=22&&x<148&&y>=64&&y<106){backSettings();return true;}
            if(y>=136&&y<184){if(x>=380&&x<560)options.clock24=false;else if(x>=574&&x<754)options.clock24=true;else return false;optionsDirty=true;return true;}
            if(y>=271&&y<320){if(x>=329&&x<419)options.utcMinutes=int16_t(hi(-720,int(options.utcMinutes)-15));else if(x>=666&&x<756)options.utcMinutes=int16_t(lo(840,int(options.utcMinutes)+15));else return false;optionsDirty=true;return true;}
            return false;
        }
        if(pane==SettingsPane::Reset){
            if(x>=22&&x<148&&y>=64&&y<106){backSettings();return true;}
            if(y>=340&&y<398){if(x<395){backSettings();return true;}if(x>=405){if(resetConfirm)resetRequest=true;else resetConfirm=true;return true;}}
            return false;
        }
        if(pane==SettingsPane::Location||pane==SettingsPane::Measurements||pane==SettingsPane::Device||pane==SettingsPane::Personalization||pane==SettingsPane::About||pane==SettingsPane::ApiKeys)
            return tapExtras(x,y,link);
        if(pane==SettingsPane::Connectivity){
            if(netUi>=1&&netUi<=3)return tapWifi(x,y,link);
            if(netUi==4||netUi==5){
                if(x>=22&&x<192&&y>=64&&y<106){netUi=0;return true;}
                if(netUi==4&&y>=352&&y<396){
                    if(options.wifi&&x>=42&&x<290){netUi=1;netTop=0;askScan=true;return true;}
                    if(link&&link->savedName[0]&&x>=310&&x<500){askForget=true;return true;}
                }
                if(netUi==5&&link&&y>=352&&y<396&&x>=430&&x<740){netUi=3;draft[0]=0;reveal=false;shift=false;symbols=false;return true;}
                return false;
            }
            if(x>=22&&x<148&&y>=64&&y<106){openSettings();return true;}
            if(x>=16&&x<784&&y>=116&&y<433&&(y-116)%109<99){
                int i=(y-116)/109;
                if(x>=680){if(i==0)options.wifi=!options.wifi;else if(i==1)options.web=!options.web;else options.matter=!options.matter;optionsDirty=true;return true;}
                if(i==0)netUi=4;else if(i==1)netUi=5;else {goHome();page=4;}
                return true;
            }
            return false;
        }
        if(x>=22&&x<148&&y>=64&&y<106){
            backSettings();return true;
        }
        if(pane==SettingsPane::DateTime)return tapDateTime(x,y);
        if(pane==SettingsPane::Display){
            if(x>=36&&x<765&&y>=153&&y<202){
                const int level=hi(0,lo(9,((x-60)*9+340)/680));
                prefs.brightness=uint8_t(10+10*level);prefsDirty=true;return true;
            }
            if(y>=260&&y<302&&x>=36&&x<761){
                int i=(x-36)/185;
                if(i>=4||(x-36)%185>=170)return false;
                const uint8_t levels[]={0,1,5,15};prefs.timeout=levels[i];prefsDirty=true;return true;
            }
            if(y>=324&&y<373&&touchAvailable){
                if(x>=16&&x<395){screenRequest=Request::Off;return true;}
                if(x>=405&&x<784){screenRequest=Request::Clock;return true;}
            }
        } else if(pane==SettingsPane::Schedule){
            if(y>=116&&y<165&&x>=665&&x<784){prefs.schedule=!prefs.schedule;prefsDirty=true;scheduleApply=true;return true;}
            if(y>=215&&y<257&&x>=28&&x<784){
                const bool end=x>=405;int lx=x-(end?405:16)-12;
                if(lx<0||lx>=356||lx%89>=83)return false;
                const int step[]={-60,-15,15,60};
                uint16_t &t=end?prefs.end:prefs.start;t=uint16_t(wrapped(t+step[lx/89]));prefsDirty=true;return true;
            }
            if(y>=280&&y<319&&x>=294&&x<754){
                int i=(x-294)/156;if(i>=3||(x-294)%156>=148)return false;
                prefs.night=Night(i);prefsDirty=true;return true;
            }
            if(y>=333&&y<371&&((x>=520&&x<585)||(x>=668&&x<733))){
                prefs.nightBrightness=uint8_t(hi(10,lo(100,int(prefs.nightBrightness)+(x<585?-5:5))));prefsDirty=true;return true;
            }
            if(prefs.schedule&&x>=587&&x<784&&y>=377&&y<409){scheduleApply=true;return true;}
        } else if(pane==SettingsPane::Alerts){
            if(y>=116&&y<358){
                int i=(y-116)/126,cy=(y-116)%126;if(i>1||cy>=116)return false;
                if(x>=676&&x<784&&cy<54){if(i)prefs.co2Alert=!prefs.co2Alert;else prefs.aqiAlert=!prefs.aqiAlert;alertPrefsDirty=true;prefsDirty=true;return true;}
                if(cy>=46&&cy<96&&((x>=365&&x<425)||(x>=595&&x<655))){
                    int sign=x<425?-1:1;
                    if(i)prefs.co2Limit=uint16_t(hi(400,lo(5000,int(prefs.co2Limit)+100*sign)));
                    else prefs.aqiLimit=uint16_t(hi(1,lo(401,int(prefs.aqiLimit)+25*sign)));
                    alertPrefsDirty=true;prefsDirty=true;return true;
                }
            }
        }
        return false;
    }
    void dateTimeSettings() {
        using namespace panelprefs;
        settingHead("Date & time");
        control(16,116,379,47,"Automatic (Wi-Fi)",!timePrefs.manual&&!timeEditing);
        control(405,116,379,47,"Manual",timePrefs.manual||timeEditing);
        const char *source=timePrefs.manual?
            (clock.minute>=0?"Manual clock active":"Manual clock needs setting"):
            (clock.minute>=0?"Internet time active":"Waiting for Wi-Fi time");
        center(400,188,timePrefsError?"Time settings could not be saved":timeEditing?"Adjust local date and time, then tap Save.":source,
               body,timePrefsError?gold:dim);
        if(timeEditing){
            const char *names[]={"Day","Month","Year","Hour","Minute"};
            const int values[]={timeDraft.day,timeDraft.month,timeDraft.year,timeDraft.hour,timeDraft.minute};
            for(int i=0;i<5;++i){
                const int x=16+i*155;
                box(x,200,148,151,16,card);
                center(x+74,226,names[i],small,dim);
                control(x+13,233,122,37,"+");
                char n[16];
                if(i==3&&!options.clock24)snprintf(n,sizeof n,"%d %s",values[i]%12?values[i]%12:12,values[i]<12?"AM":"PM");
                else snprintf(n,sizeof n,i==2?"%04d":"%02d",values[i]);
                center(x+74,301,n,title,text);
                control(x+13,309,122,37,"-");
            }
            control(16,360,246,43,"Cancel");
            control(274,360,510,43,"Save manual time",true);
        }else{
            box(16,200,768,145,18,card);
            Color tc=clock.minute>=0?mint:dim;
            largeCenter(375,271,clock.digits,clocktype::aqi,tc,-1);
            print(375+largeWidth(clock.digits,clocktype::aqi,-1)/2+12,266,clock.period,title,tc);
            center(400,303,clock.minute>=0?clock.date:timePrefs.manual?"Tap Manual to set the clock.":"Connect to the internet or set manually.",nav,dim);
            center(400,327,networkEpoch?"Network time available":"No synchronized network time",small,dim);
            control(16,360,768,43,"Time zone & clock format");
        }
    }
    bool tapDateTime(int x,int y) {
        using namespace panelprefs;
        if(y>=116&&y<163){
            if(x>=16&&x<395){timeEditing=false;timeAction=TimeAction::Automatic;return true;}
            if(x>=405&&x<784){
                if(!timeEditing){
                    timeDraft=DateEdit{};
                    if(!timeDraft.fromUtc(clock.utc,utcOffset())&&!timeDraft.fromUtc(networkEpoch,utcOffset()))
                        timeDraft.fromUtc(timePrefs.savedManual,utcOffset());
                }
                timeEditing=true;return true;
            }
        }
        if(timeEditing&&x>=16&&x<784){
            const int i=(x-16)/155,lx=(x-16)%155;
            if(i<5&&lx>=13&&lx<135){
                if(y>=233&&y<270){timeDraft.step(i,1);return true;}
                if(y>=309&&y<346){timeDraft.step(i,-1);return true;}
            }
        }
        if(y>=360&&y<403){
            if(timeEditing){
                if(x>=16&&x<262){timeEditing=false;return true;}
                if(x>=274&&x<784&&timeDraft.valid()){
                    timeAction=TimeAction::SetManual;timeEditing=false;return true;
                }
            }else if(x>=16&&x<784){openSettings(SettingsPane::ClockFormat);return true;}
        }
        return false;
    }
    #include "ExtrasUI.h"
    void settingsDraw(const View &v,const Link &net,Time now) {
        switch(pane){
            case SettingsPane::Menu:settingsMenu(net);break;
            case SettingsPane::DisplayGroup:case SettingsPane::AirGroup:case SettingsPane::OutdoorGroup:case SettingsPane::DeviceGroup:groupScreen();break;
            case SettingsPane::ClockFormat:clockFormatScreen();break;
            case SettingsPane::Reset:resetScreen();break;
            case SettingsPane::ChangePin:pinScreen(true);break;
            case SettingsPane::Display:displaySettings();break;
            case SettingsPane::Schedule:scheduleSettings();break;
            case SettingsPane::Connectivity:connect(net);break;
            case SettingsPane::Alerts:alertSettings(v);break;
            case SettingsPane::Device:diagnosticsScreen(net,now);break;
            case SettingsPane::Location:locationScreen(net);break;
            case SettingsPane::Measurements:measurementsScreen();break;
            case SettingsPane::Personalization:personalizationScreen();break;
            case SettingsPane::About:aboutScreen();break;
            case SettingsPane::ApiKeys:apiScreen(net);break;
            case SettingsPane::DateTime:dateTimeSettings();break;
        }
    }
    void bedside(const View &v) {
        fill(0,0,800,480,0);
        largeCenter(400,235,clock.digits,clocktype::bed,text,-4);
        if(clock.minute>=0){
            center(400,277,clock.period,title,mint);
            char date[50];snprintf(date,sizeof date,"%s, %s",clock.day,clock.longDate);center(400,324,date,title,dim);
        }else center(400,324,timePrefs.manual?"Set manual time in Settings":"Waiting for internet time",nav,dim);
        char a[24]="AQI --",t[30]="Temp --",c[24]="CO₂ --";
        const int n=indoorScore(v);
        if(v.current&&n>=0)snprintf(a,sizeof a,"AQI %d%s",n,!usa&&n==SEVERE?"+":"");
        if(v.current&&isfinite(v.raw[TEMP]))snprintf(t,sizeof t,"%.1f%s",double(custom.displayTemp(v.raw[TEMP])),custom.unit());
        if(v.current&&isfinite(v.raw[CO2]))snprintf(c,sizeof c,"CO₂ %.0f",double(v.raw[CO2]));
        center(190,388,a,title,n<0?dim:tone(scoreColor(n)));
        center(400,388,t,title,blue);center(610,388,c,title,alertMask&2?gold:dim);
        if(alertMask)center(400,425,alertMask==3?"AQI + CO₂ alert":alertMask&1?"AQI alert":"CO₂ alert",nav,gold);
        center(400,462,"Tap anywhere to wake",small,dim);
    }
    void draw(const View &v,const Link &net,const History &h,Time now) {
        fill(0,0,800,480,bg); header(v,net);
        if(page==0) duo(v,net,now); else if(page==1) all(v);
        else if(page==2) chart(h,now);
        else if(page==5){if(outdoorVisible())outside(net);else duo(v,net,now);}
        else if(page==6)ranges(v,net.out);
        else if(page==4) {
            if(options.matter&&net.up&&!net.direct)appleHome(net.home);
            else {
                box(16,60,768,344,22,card);
                control(24,62,170,32,"< Connectivity");
                center(400,142,"Apple Home",title,text);
                center(400,205,options.matter?"Home Wi-Fi required":"Apple Home is off",title,gold);
                center(400,242,options.matter?"Connect the monitor before pairing with Matter.":"Enable Apple Home in Connectivity to pair.",body,dim);
                control(220,270,360,75,"Connectivity");
            }
        } else if(page==7)pinScreen(false);
        else if(page==3&&settingsUnlocked)settingsDraw(v,net,now);
        else duo(v,net,now);
    }
};
}
