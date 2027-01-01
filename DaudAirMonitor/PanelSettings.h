#pragma once
#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <stdio.h>
#include <time.h>

namespace panelprefs {
using Ms=uint64_t;
enum class Night : uint8_t { Dim, Clock, Off };
enum class Mode : uint8_t { Normal, Dim, Clock, Off };
enum class Request : uint8_t { None, Clock, Off };
inline const char *modeName(Mode mode) {
    switch(mode){case Mode::Normal:return "Dashboard";case Mode::Dim:return "Dimmed";case Mode::Clock:return "Bedside clock";case Mode::Off:return "Screen off";}
    return "Dashboard";
}
inline const char *nightName(Night mode) {
    switch(mode){case Night::Dim:return "Dim";case Night::Clock:return "Clock";case Night::Off:return "Off";}
    return "Dim";
}
struct Config {
    uint8_t brightness=100, nightBrightness=25, timeout=0; // timeout: 0=never, 1,5,15 minutes
    bool schedule=false;
    uint16_t start=22*60, end=6*60+30;
    Night night=Night::Dim;
    bool aqiAlert=true, co2Alert=true;
    uint16_t aqiLimit=101, co2Limit=1000;
    static constexpr size_t bytes=16;
    bool valid() const {
        return brightness>=10&&brightness<=100&&nightBrightness>=10&&nightBrightness<=100
            &&(timeout==0||timeout==1||timeout==5||timeout==15)
            &&start<1440&&end<1440&&uint8_t(night)<=2
            &&aqiLimit>=1&&aqiLimit<=401&&co2Limit>=400&&co2Limit<=5000;
    }
    void encode(uint8_t (&b)[bytes]) const {
        b[0]=1;b[1]=brightness;b[2]=nightBrightness;b[3]=timeout;
        b[4]=uint8_t(night);b[5]=(schedule?1:0)|(aqiAlert?2:0)|(co2Alert?4:0);
        auto put=[&](int pos,uint16_t val){b[pos]=uint8_t(val);b[pos+1]=uint8_t(val>>8);};
        put(6,start);put(8,end);put(10,aqiLimit);put(12,co2Limit);
        b[14]=0;b[15]=0;
    }
    bool decode(const uint8_t (&b)[bytes]) {
        if(b[0]!=1||(b[5]&~7u)||b[14]||b[15])return false;
        auto get=[&](int pos){return uint16_t(b[pos]|(uint16_t(b[pos+1])<<8));};
        Config x;
        x.brightness=b[1];x.nightBrightness=b[2];x.timeout=b[3];x.night=Night(b[4]);
        x.schedule=b[5]&1;x.aqiAlert=b[5]&2;x.co2Alert=b[5]&4;
        x.start=get(6);x.end=get(8);x.aqiLimit=get(10);x.co2Limit=get(12);
        if(!x.valid())return false;
        *this=x;return true;
    }
};
inline int wrapped(int minute){return (minute%1440+1440)%1440;}
inline bool inSchedule(const Config &c,int minute) {
    if(!c.schedule||minute<0||minute>=1440||c.start==c.end)return false;
    return c.start<c.end ? minute>=c.start&&minute<c.end : minute>=c.start||minute<c.end;
}
// Manual display time is deliberately independent of the system UTC clock:
// NTP, HTTPS certificate validation, outdoor freshness and Matter retain
// real network time. A manual clock runs on the existing monotonic timer.
constexpr int64_t istOffset=19800LL;
constexpr int64_t firstManual=1704067200LL-50400LL; // 2024-01-01 00:00 IST
constexpr int64_t endManual=4102444800LL+43200LL;   // 2100-01-01 00:00 IST, exclusive
inline bool validManualTime(int64_t utc){return utc>=firstManual&&utc<endManual;}
inline bool validNetworkTime(int64_t utc){return utc>=1704067200LL&&utc<4102444800LL;}
inline bool leapYear(int y){return y%4==0&&(y%100!=0||y%400==0);}
inline int monthDays(int y,int m){
    const int days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    return m>=1&&m<=12?days[m-1]+(m==2&&leapYear(y)?1:0):0;
}
struct DateEdit {
    int day=1,month=1,year=2026,hour=12,minute=0;
    bool valid()const{return year>=2024&&year<=2099&&month>=1&&month<=12&&day>=1&&day<=monthDays(year,month)&&hour>=0&&hour<24&&minute>=0&&minute<60;}
    int64_t toUtc(int64_t offset=istOffset)const{
        if(!valid())return 0;
        int64_t days=0;
        for(int y=1970;y<year;++y)days+=365+(leapYear(y)?1:0);
        for(int m=1;m<month;++m)days+=monthDays(year,m);
        days+=day-1;
        return days*86400LL+hour*3600LL+minute*60LL-offset;
    }
    bool fromUtc(int64_t utc,int64_t offset=istOffset){
        if(!validManualTime(utc))return false;
        const time_t local=static_cast<time_t>(utc+offset);
        struct tm t{};
        if(!gmtime_r(&local,&t))return false;
        DateEdit d;
        d.day=t.tm_mday;d.month=t.tm_mon+1;d.year=t.tm_year+1900;d.hour=t.tm_hour;d.minute=t.tm_min;
        if(!d.valid())return false;
        *this=d;return true;
    }
    void step(int field,int step){
        if(step!=1&&step!=-1)return;
        switch(field){
            case 0:day=1+(day-1+step+monthDays(year,month))%monthDays(year,month);break;
            case 1:month=1+(month-1+step+12)%12;break;
            case 2:year=2024+(year-2024+step+76)%76;break;
            case 3:hour=(hour+step+24)%24;break;
            case 4:minute=(minute+step+60)%60;break;
            default:return;
        }
        if(day>monthDays(year,month))day=monthDays(year,month);
    }
};
struct TimePrefs {
    bool manual=false;
    // A saved pair is a manual clock value and the real UTC value at
    // the same instant. It restores the offset after a reboot with NTP.
    // If real UTC was unavailable, savedManual is only an editor seed.
    int64_t savedManual=0,savedNetwork=0;
    static constexpr size_t bytes=18;
    bool valid()const{
        return (savedManual==0||validManualTime(savedManual))
            &&(savedNetwork==0||(validNetworkTime(savedNetwork)&&savedManual!=0))
            &&(!manual||savedManual!=0);
    }
    void encode(uint8_t (&b)[bytes])const{
        b[0]=1;b[1]=manual?1:0;
        const uint64_t a=static_cast<uint64_t>(savedManual),n=static_cast<uint64_t>(savedNetwork);
        for(unsigned i=0;i<8;++i){b[2+i]=uint8_t(a>>(8*i));b[10+i]=uint8_t(n>>(8*i));}
    }
    bool decode(const uint8_t (&b)[bytes]){
        if(b[0]!=1||b[1]>1)return false;
        uint64_t a=0,n=0;
        for(unsigned i=0;i<8;++i){a|=uint64_t(b[2+i])<<(8*i);n|=uint64_t(b[10+i])<<(8*i);}
        if(a>4102488000ULL||n>4102444800ULL)return false;
        TimePrefs p;p.manual=b[1]!=0;p.savedManual=static_cast<int64_t>(a);p.savedNetwork=static_cast<int64_t>(n);
        if(!p.valid())return false;
        *this=p;return true;
    }
};
struct ManualTime {
    int64_t anchor=0;
    Ms at=0;
    bool set(TimePrefs &p,int64_t utc,int64_t network,Ms now){
        if(!validManualTime(utc))return false;
        p.manual=true;p.savedManual=utc;p.savedNetwork=validNetworkTime(network)?network:0;
        anchor=utc;at=now;return true;
    }
    void automatic(TimePrefs &p){p.manual=false;anchor=0;at=0;}
    int64_t read(TimePrefs &p,int64_t network,Ms now,bool &save){
        save=false;
        if(!p.manual)return validNetworkTime(network)?network:0;
        if(!anchor&&p.savedNetwork&&validNetworkTime(network)){
            const int64_t restored=p.savedManual+(network-p.savedNetwork);
            if(validManualTime(restored)){anchor=restored;at=now;}
        }
        if(!anchor||now<at)return 0;
        const int64_t running=anchor+static_cast<int64_t>((now-at)/1000);
        if(!validManualTime(running))return 0;
        // Once NTP catches up after an offline manual entry, capture the
        // relation exactly once so that the manual offset can be restored.
        if(!p.savedNetwork&&validNetworkTime(network)){
            p.savedManual=running;p.savedNetwork=network;save=true;
        }
        return running;
    }
};
enum class TimeAction : uint8_t { None, Automatic, SetManual };
inline void timeParts12(int minute,char (&digits)[6],char (&period)[3]){
    if(minute<0||minute>=1440){snprintf(digits,sizeof digits,"--:--");period[0]=0;return;}
    const int h=minute/60;
    snprintf(digits,sizeof digits,"%d:%02d",h%12?h%12:12,minute%60);
    snprintf(period,sizeof period,"%s",h<12?"AM":"PM");
}
inline void timeLabel12(char (&label)[10],int minute,bool clock24=false){
    if(clock24&&minute>=0&&minute<1440){snprintf(label,sizeof label,"%02d:%02d",minute/60,minute%60);return;}
    char digits[6],period[3];timeParts12(minute,digits,period);
    snprintf(label,sizeof label,"%s%s%s",digits,period[0]?" ":"",period);
}
struct Clock {
    int minute=-1; // local minute of day, -1 if wall clock not yet synchronized
    int64_t utc=0;
    char hhmm[6]="--:--", date[32]="Waiting for network time";
    char digits[6]="--:--",period[3]="",day[12]="",longDate[28]="";
    void read(int64_t epoch,int64_t offset=istOffset,bool clock24=false) {
        if(!validManualTime(epoch)){*this=Clock{};return;}
        utc=epoch;
        // Display-only fixed local offset; outdoor service and system remain UTC.
        time_t local=static_cast<time_t>(utc+offset);
        struct tm t{};
        if(!gmtime_r(&local,&t)){*this=Clock{};return;}
        minute=t.tm_hour*60+t.tm_min;
        strftime(hhmm,sizeof hhmm,"%H:%M",&t);
        timeParts12(minute,digits,period);
        if(clock24){snprintf(digits,sizeof digits,"%02d:%02d",t.tm_hour,t.tm_min);period[0]=0;}
        strftime(day,sizeof day,"%A",&t);
        strftime(longDate,sizeof longDate,"%d %B %Y",&t);
        if(longDate[0]=='0') {for(unsigned i=0;i<sizeof longDate-1;++i){longDate[i]=longDate[i+1];if(!longDate[i])break;}}
        strftime(date,sizeof date,"%a, %d %b %Y",&t);
    }
};
inline void timeLabel(char (&s)[6],uint16_t minutes) {
    const unsigned h=(minutes%1440u)/60u,m=minutes%60u;
    s[0]=char('0'+h/10);s[1]=char('0'+h%10);s[2]=':';
    s[3]=char('0'+m/10);s[4]=char('0'+m%10);s[5]=0;
}
struct Runtime {
    Ms lastTouch=0, wakeUntil=0;
    Request manual=Request::None;
    static constexpr Ms wakeMs=300000;
    Mode mode(const Config &c,int minute,Ms now,bool touchAvailable=true) const {
        // Do not trap a user in a noninteractive view if touch wasn't detected.
        const bool nightActive=now>=wakeUntil&&inSchedule(c,minute);
        if(touchAvailable) {
            if(manual==Request::Off)return Mode::Off;
            if(manual==Request::Clock)return Mode::Clock;
            // An explicit overnight clock/off profile takes precedence over
            // the idle timer. The timer still applies in dashboard modes.
            if(nightActive&&c.night==Night::Off)return Mode::Off;
            if(nightActive&&c.night==Night::Clock)return Mode::Clock;
            if(c.timeout&&now>=lastTouch&&now-lastTouch>=Ms(c.timeout)*60000)return Mode::Off;
        }
        return nightActive&&c.night==Night::Dim?Mode::Dim:Mode::Normal;
    }
    void request(Request r) { manual=r; }
    // First touch in an off/clock view wakes only; it never activates a control.
    bool touch(Ms now,Mode was) {
        lastTouch=now;
        if(was==Mode::Off||was==Mode::Clock){wake(now);return true;}
        if(now<wakeUntil)wakeUntil=now+wakeMs;
        return false;
    }
    void wake(Ms now){manual=Request::None;lastTouch=now;wakeUntil=now+wakeMs;}
    // A deliberate schedule enable/disable or Apply now cancels the
    // temporary interaction override, even immediately after touch-to-wake.
    void applySchedule(Ms now){manual=Request::None;lastTouch=now;wakeUntil=0;}
    void changed(Ms now){manual=Request::None;lastTouch=now;if(now<wakeUntil)wakeUntil=now+wakeMs;else wakeUntil=0;}
};
inline int brightness(const Config &c,Mode mode) {
    if(mode==Mode::Dim||mode==Mode::Clock) return c.nightBrightness<c.brightness?c.nightBrightness:c.brightness;
    return c.brightness;
}
// Scale RGB565 in place. No extra framebuffer, no allocation, no PWM.
// Lookup tables keep the render cost low; 100% is a true no-op.
inline void dimPixels(uint16_t *pixels,size_t count,int percent) {
    if(!pixels||percent>=100)return;
    if(percent<0)percent=0;
    uint16_t red[32],green[64],blue[32];
    for(unsigned i=0;i<32;++i){unsigned n=(i*unsigned(percent)+50)/100;red[i]=uint16_t(n<<11);blue[i]=uint16_t(n);}
    for(unsigned i=0;i<64;++i)green[i]=uint16_t(((i*unsigned(percent)+50)/100)<<5);
    for(size_t i=0;i<count;++i){uint16_t p=pixels[i];pixels[i]=red[p>>11]|green[(p>>5)&63]|blue[p&31];}
}
struct Gate {
    bool active=false, pending=false;
    Ms since=0;
    bool update(Ms now,bool enabled,bool valid,float value,int threshold,int hysteresis) {
        bool previous=active;
        if(!enabled||!valid||!isfinite(value)){active=false;pending=false;return previous!=active;}
        bool desired=active?value>=((threshold>hysteresis)?threshold-hysteresis:threshold):value>=threshold;
        if(desired==active){pending=false;return false;}
        if(!pending){pending=true;since=now;return false;}
        if(now>=since&&now-since>=15000){active=desired;pending=false;}
        return previous!=active;
    }
    void reset(){*this=Gate{};}
};
struct Alerts {
    Gate aqi,co2;
    unsigned mask() const{return (aqi.active?1u:0u)|(co2.active?2u:0u);}
    bool update(const Config &c,Ms now,bool valid,int score,float ppm) {
        bool a=aqi.update(now,c.aqiAlert,valid&&score>=0,float(score),c.aqiLimit,10);
        bool b=co2.update(now,c.co2Alert,valid,ppm,c.co2Limit,100);
        return a||b;
    }
};
}
