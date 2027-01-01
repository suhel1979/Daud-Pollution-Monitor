#pragma once
#include "AirData.h"
#include "ReadingGuide.h"
#include "src/qr/RoomQR.h"

// Data here never enters the HTTP API. Only a local screen or serial command
// can request a pairing window. The radio runs Matter over the existing LAN.
namespace roomhome {
enum class State : uint8_t { Waiting, Standby, Open, Busy, Paired, Failed };
struct Panel {
    State state = State::Waiting;
    bool identifying = false, ipv6Missing = false, dataError = false;
    char digits[13] = {};
    uint8_t qr[roomqr_BUFFER_LEN_FOR_VERSION(4)] = {};
    void hide() {
        memset(digits,0,sizeof digits);
        memset(qr,0,sizeof qr);
    }
    // The core supplies a URL string. Decode its local data field, never
    // visit the URL or include the setup payload on the website.
    bool makeQR(const char *url) {
        memset(qr,0,sizeof qr);
        const char *p=url ? strstr(url,"?data=") : nullptr;
        if(!p) return false;
        p+=6;
        char payload[80]="MT:";
        if(strncmp(p,"MT:",3)==0) p+=3;
        else if(strncmp(p,"MT%3A",5)==0 || strncmp(p,"MT%3a",5)==0) p+=5;
        else return false;
        size_t n=strlen(p);
        if(n<19 || n>sizeof(payload)-4 || strspn(p,"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-.")!=n)
            return false;
        memcpy(payload+3,p,n+1);
        uint8_t tmp[sizeof qr];
        bool ok=roomqr_encodeText(payload,tmp,qr,roomqr_Ecc_MEDIUM,1,4,roomqr_Mask_AUTO,true);
        if(!ok) qr[0]=0;
        return ok;
    }
};
inline uint8_t quality(const room::View &v,bool usa=true) {
    // Matter enum 0 is Unknown. The six Daud Air Monitor particle bands map to 1..6.
    const int score=usa?room::usPair(v.fine,v.coarse):v.index;
    return v.current&&score>=0?uint8_t((usa?guide::outsideAQI(score).color:room::band(score))+1):0;
}
void prepare(Panel &panel);
bool tick(Panel &panel, const room::Model &model, room::Time now, bool connected,bool usa=true);
void request(Panel &panel, bool serial);
void repair(Panel &panel);
bool addLocalName(uint32_t ip);
void removeLocalName();
}
