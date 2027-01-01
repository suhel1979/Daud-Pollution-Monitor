#pragma once
#include "AirData.h"

namespace guide {
// Color slots are shared by the LCD and the web data. Text remains meaningful
// without color. The first six slots also track the existing PM index bands.
enum Tone : int { Missing=-1, Green=0, Yellow, Orange, Red, Purple, Rose, Blue };
struct Rating { int color; const char *word; };
inline Rating none() {return {Missing,"No data"};}
inline Rating pm(float ug, bool fine) {
    int n=room::subIndex(ug,fine);
    return n<0 ? none() : Rating{room::band(n),room::label(n)};
}
inline Rating temperature(float c,bool outdoor=false) {
    if(!isfinite(c))return none();
    c=roundf(c*10.f)/10.f;
    if(c<10)return {Blue,"Cold"};
    if(c<18)return {Blue,"Cool"};
    if(c<=24)return {Green,outdoor?"Mild":"In range"};
    if(c<30)return {Yellow,"Warm"};
    if(c<35)return {Orange,"Hot"};
    return {Red,"Very hot"};
}
inline Rating outsideAQI(int n);
inline Rating usParticles(float ug, bool fine);
inline Rating reading(const room::Values &v,int field,bool usa=false) {
    if(field<0 || field>=room::FIELDS || !isfinite(v[field]))return none();
    const float x=field==room::RH?roundf(v[field]*10.f)/10.f:v[field];
    if(field!=room::TEMP && x<0)return none();
    switch(field) {
    case room::PM25: return usa ? usParticles(x,true) : pm(x,true);
    case room::PM10: return usa ? usParticles(x,false) : pm(x,false);
    // Only PM2.5 and PM10 have corresponding AQI bands.
    // Smaller size fractions borrow the enclosing size group's color.
    case room::PM1:  return isfinite(v[room::PM25])?Rating{(usa?usParticles(v[room::PM25],true):pm(v[room::PM25],true)).color,usa?"Via PM2.5":"Via PM2.5"}:Rating{Missing,"Unrated"};
    case room::PM4:  return isfinite(v[room::PM10])?Rating{(usa?usParticles(v[room::PM10],false):pm(v[room::PM10],false)).color,"Via PM10"}:Rating{Missing,"Unrated"};
    case room::CO2:
        if(x<=0)return none();
        if(x<800)return {Green,"Good"};
        if(x<=1500)return {Yellow,"Fair"};
        return {Red,"High"};
    case room::TEMP:return temperature(x);
    case room::RH:
        if(x>100)return none();
        if(x<30)return {Yellow,"Dry"};
        if(x<=50)return {Green,"Ideal"};
        if(x<60)return {Yellow,"Humid"};
        if(x<=80)return {Orange,"High"};
        return {Red,"Very high"};
    case room::VOC: case room::NOX: {
        if(x<1 || x>500)return none();
        bool voc=field==room::VOC;
        if(x<(voc?150:20))return {Green,"Low"};
        if(x<(voc?250:150))return {Yellow,"Raised"};
        if(x<(voc?400:300))return {Orange,"High"};
        return {Red,"Very high"};
    }
    default:return none();
    }
}
inline Rating usParticles(float ug, bool fine) {
    int n=room::usSubIndex(ug,fine);
    return n<0 ? none() : outsideAQI(n);
}
inline Rating indiaAQI(int n) {
    if(n<0)return none();
    return {room::band(n), room::label(n)};
}
inline Rating outsideAQI(int n) {
    if(n<0)return none();
    if(n<=50)return {Green,"Good"};
    if(n<=100)return {Yellow,"Moderate"};
    if(n<=150)return {Orange,"Sensitive groups"};
    if(n<=200)return {Red,"Unhealthy"};
    if(n<=300)return {Purple,"Very unhealthy"};
    return {Rose,"Hazardous"};
}
inline const char *name(int m) {
    const char *a[]={"PM1","PM2.5","PM4","PM10","Humidity","Temperature","VOC","NOₓ","CO₂"};
    return a[m];
}
inline const char *unit(int m) {
    const char *a[]={"µg/m³","µg/m³","µg/m³","µg/m³","% RH","°C","index","index","ppm"};
    return a[m];
}
struct Entry {int color;const char* range;const char* label;};
struct Legend {const Entry *row; int count; const char *note; const char *note2;};
constexpr int WEATHER=room::FIELDS, US_AQI=room::FIELDS+1, INDIA_AQI=room::FIELDS+2;
inline Legend legend(int field,bool usa=false) {
    static const Entry p25[]={{Green,"0–30","Good"},{Yellow,"31–60","Satisfactory"},{Orange,"61–90","Moderate"},{Red,"91–120","Poor"},{Purple,"121–250","Very poor"},{Rose,"251+","Severe"}};
    static const Entry p10[]={{Green,"0–50","Good"},{Yellow,"51–100","Satisfactory"},{Orange,"101–250","Moderate"},{Red,"251–350","Poor"},{Purple,"351–430","Very poor"},{Rose,"431+","Severe"}};
    static const Entry gas[]={{Green,"1 to <150","Low"},{Yellow,"150 to <250","Raised"},{Orange,"250 to <400","High"},{Red,"400–500","Very high"}};
    static const Entry nox[]={{Green,"1 to <20","Low"},{Yellow,"20 to <150","Raised"},{Orange,"150 to <300","High"},{Red,"300–500","Very high"}};
    static const Entry rh[]={{Yellow,"Below 30","Dry"},{Green,"30–50","Ideal"},{Yellow,"Over 50 to <60","Humid"},{Orange,"60–80","High"},{Red,"Above 80","Very high"}};
    static const Entry temp[]={{Blue,"Below 10","Cold"},{Blue,"10 to <18","Cool"},{Green,"18–24","In range"},{Yellow,"Over 24 to <30","Warm"},{Orange,"30 to <35","Hot"},{Red,"35+","Very hot"}};
    static const Entry carbon[]={{Green,"Below 800","Good"},{Yellow,"800–1500","Fair"},{Red,"Over 1500","High"}};
    static const Entry usPm[]={{Green,"0–9","Good"},{Yellow,"9.1–35.4","Moderate"},{Orange,"35.5–55.4","Sensitive groups"},{Red,"55.5–125.4","Unhealthy"},{Purple,"125.5–225.4","Very unhealthy"},{Rose,"225.5+","Hazardous"}};
    static const Entry usCoarse[]={{Green,"0–54","Good"},{Yellow,"55–154","Moderate"},{Orange,"155–254","Sensitive groups"},{Red,"255–354","Unhealthy"},{Purple,"355–424","Very unhealthy"},{Rose,"425+","Hazardous"}};
    static const Entry india[]={{Green,"0–50","Good"},{Yellow,"51–100","Satisfactory"},{Orange,"101–200","Moderate"},{Red,"201–300","Poor"},{Purple,"301–400","Very poor"},{Rose,"401–500","Severe"}};
    static const Entry us[]={{Green,"0–50","Good"},{Yellow,"51–100","Moderate"},{Orange,"101–150","Sensitive groups"},{Red,"151–200","Unhealthy"},{Purple,"201–300","Very unhealthy"},{Rose,"301+","Hazardous"}};
    static const Entry weather[]={{Blue,"Below 10","Cold"},{Blue,"10 to <18","Cool"},{Green,"18–24","Mild"},{Yellow,"Over 24 to <30","Warm"},{Orange,"30 to <35","Hot"},{Red,"35+","Very hot"}};
    switch(field) {
    case INDIA_AQI:return {india,6,"Station concentrations use CPCB breakpoints. A model result is not a bulletin.","Three pollutants, including PM, make a full index. Fewer are marked PM."};
    case US_AQI:return {us,6,"101–150 is unhealthy for sensitive groups on the US AQI scale.","Outdoor US values come from a station or the CAMS model."};
    case WEATHER:return {weather,6,"Open-Meteo estimates outdoor temperature at 2 m above the ground.","These display bands describe temperature. They are not weather alerts."};
    case room::PM1:return {usa?usPm:p25,6,usa?"PM1 has no US AQI band. The colors below refer to PM2.5.":"PM1 has no separate Indian AQI band. The colors below refer to PM2.5.","The PM1 number is measured. Its color follows the PM2.5 sample."};
    case room::PM4:return {usa?usCoarse:p10,6,usa?"PM4 has no US AQI band. The colors below refer to PM10.":"PM4 has no separate Indian AQI band. The colors below refer to PM10.","The PM4 number is measured. Its color follows the PM10 sample."};
    case room::PM25:case room::PM10:
        if(usa)return {field==room::PM25?usPm:usCoarse,6,"US mode colors this sample with EPA particle breakpoints.","The dial still uses up to one minute. Readings shows the latest sample."};
        return {field==room::PM25?p25:p10,6,"India uses 24-hour PM averages. This monitor estimates short-term levels.","The dial uses up to one minute of data. Readings shows the latest sample."};
    case room::CO2:return {carbon,3,"CO₂ indicates ventilation in occupied rooms. Look for sustained changes.","Persistent levels above 1500 ppm suggest poor ventilation."};
    case room::TEMP:return {temp,6,"18–24 °C is a comfort reference. Personal preferences and climate vary.","Colors are display cues. They do not indicate a heat or cold emergency."};
    case room::RH:return {rh,5,"The US EPA recommends 30–50% indoor humidity where practical.","60–80% is high. Above 80% is very high and can encourage mold growth."};
    default:return {field==room::VOC?gas:nox,4,field==room::VOC?"The VOC index compares recent conditions with a baseline near 100.":"The NOₓ index compares recent conditions with a baseline near 1.","Colors follow Sensirion fan examples. They do not measure toxicity."};
    }
}
}
