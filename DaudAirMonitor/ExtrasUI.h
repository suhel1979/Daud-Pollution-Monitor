// Included inside panelui::Screen. Render and touch targets share dimensions.
    enum class Editor:uint8_t { None,City,Postal,Coordinates,Name,WaqiKey,CpcbKey };
    Editor editor=Editor::None;
    deviceprefs::Config custom;
    bool customDirty=false,locationDirty=false,refreshOutdoor=false,queryPending=false,restartRequest=false,restartConfirm=false;
    bool customSaveError=false,showCatalog=false,apiDirty=false,apiSaveError=false;
    int clearConfirm=-1;
    uint32_t querySerial=0;
    outdoors::Job query;
    outdoors::Catalog catalog;
    char customStatus[90]{};
    unsigned long freeHeap=0,freePsram=0,totalHeap=0,totalPsram=0,sensorAge=0;
    bool sensorCurrent=false,sensorSeen=false;uint32_t sensorFlags=0;
    void requestQuery(outdoors::Query kind,const char *q=""){
        query=outdoors::Job{};query.kind=kind;query.serial=++querySerial;
        snprintf(query.query,sizeof query.query,"%s",q);
        catalog=outdoors::Catalog{};catalog.kind=kind;catalog.serial=query.serial;catalog.busy=true;
        queryPending=true;showCatalog=true;
    }
    void setLocation(const outdoors::GeoChoice &g){
        auto &p=custom.location;p.automatic=false;p.lat=g.lat;p.lon=g.lon;
        snprintf(p.city,sizeof p.city,"%s",g.city);snprintf(p.region,sizeof p.region,"%s",g.region);
        snprintf(p.country,sizeof p.country,"%s",g.country);p.unpin();
        locationDirty=customDirty=true;showCatalog=false;customStatus[0]=0;
    }
    bool chooseCatalog(unsigned i){
        if(catalog.busy||i>=catalog.count)return false;
        if(catalog.kind==outdoors::Query::Geocode)setLocation(catalog.places[i]);
        else if(catalog.kind==outdoors::Query::IndiaStations||catalog.kind==outdoors::Query::USStations){
            auto &p=custom.location;p.source=deviceprefs::Source::Station;
            p.provider=catalog.kind==outdoors::Query::IndiaStations?deviceprefs::Provider::India:deviceprefs::Provider::US;
            snprintf(p.station,sizeof p.station,"%s",catalog.stations[i].name);p.uid=catalog.stations[i].uid;
            locationDirty=customDirty=true;showCatalog=false;
        }else return false;
        return true;
    }
    bool secretEditor()const{return editor==Editor::WaqiKey||editor==Editor::CpcbKey;}
    void apiChanged(){apiDirty=true;locationDirty=true;custom.location.normalize();customDirty=true;clearConfirm=-1;}
    bool setApiKey(bool india,const char *key){
        if(!custom.location.api.set(india,key))return false;
        apiChanged();return true;
    }
    void clearApiKey(bool india){custom.location.api.clear(india);apiChanged();}
    void setModeled(bool on){custom.location.api.model=on;apiChanged();}
    void beginEditor(Editor e){
        editor=e;clearSecret();shift=false;symbols=false;customStatus[0]=0;clearConfirm=-1;
        if(secretEditor()){snprintf(draft,sizeof draft,"%s",e==Editor::CpcbKey?custom.location.api.cpcb:custom.location.api.waqi);reveal=true;}
        if(e==Editor::Name)snprintf(draft,sizeof draft,"%s",custom.name);
        if(e==Editor::Coordinates&&!custom.location.automatic)snprintf(draft,sizeof draft,"%.5f, %.5f",custom.location.lat,custom.location.lon);
    }
    bool acceptEditor(){
        if(secretEditor()){
            if(!setApiKey(editor==Editor::CpcbKey,draft)){snprintf(customStatus,sizeof customStatus,"Use a valid key: letters, digits, - or _.");return true;}
        }else if(editor==Editor::Name){
            if(!draft[0]||strlen(draft)>32){snprintf(customStatus,sizeof customStatus,"Use 1 to 32 characters.");return true;}
            snprintf(custom.name,sizeof custom.name,"%s",draft);customDirty=true;
        }else if(editor==Editor::Coordinates){
            outdoors::GeoChoice g;
            if(!deviceprefs::parseCoords(draft,g.lat,g.lon)){snprintf(customStatus,sizeof customStatus,"Enter latitude, longitude (example 28.61, 77.21).");return true;}
            snprintf(g.city,sizeof g.city,"Manual coordinates");setLocation(g);
        }else{
            if(strlen(draft)<2){snprintf(customStatus,sizeof customStatus,"Enter at least two characters.");return true;}
            requestQuery(outdoors::Query::Geocode,draft);
        }
        editor=Editor::None;clearSecret();return true;
    }
    bool tapEditor(int x,int y){
        if(x>=22&&x<148&&y>=64&&y<106){editor=Editor::None;clearSecret();return true;}
        if(secretEditor()&&x>=676&&x<772&&y>=116&&y<190){memset(draft,0,sizeof draft);customStatus[0]=0;return true;}
        Spot keys[40];int n=spots(keys,40);
        for(int i=0;i<n;i++){
            const Spot &k=keys[i];
            if(x<k.x||x>=k.x+k.w||y<k.y||y>=k.y+k.h)continue;
            if(k.act==ACT_SHIFT)shift=!shift;
            else if(k.act==ACT_MODE){symbols=!symbols;shift=false;}
            else if(k.act==ACT_BACK){size_t len=strlen(draft);if(len)draft[len-1]=0;}
            else if(k.act==ACT_JOIN)return acceptEditor();
            else if(k.act==ACT_CHAR||k.act==ACT_SPACE){
                size_t len=strlen(draft),limit=secretEditor()?160:editor==Editor::Name?32:95;
                if(len<limit){char c=k.act==ACT_SPACE?' ':k.ch;if(shift&&c>='a'&&c<='z'){c-=32;shift=false;}if(!secretEditor()||strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-",c)){draft[len]=c;draft[len+1]=0;}}
            }
            customStatus[0]=0;return true;
        }
        return false;
    }
    void keyLines(const char *value,int x,int baseline,int maxWidth){
        const char *start=value;
        while(*start){
            char row[161]{};size_t count=0;int pixels=0;
            while(start[count]){
                unsigned c=uint8_t(start[count]);int advance=small.glyph[(c>=32&&c<=126?c:'?')-32].advance;
                if(count&&pixels+advance>maxWidth)break;
                pixels+=advance;row[count]=char(c);++count;
            }
            print(x,baseline,row,small,text);
            start+=count;baseline+=14;memset(row,0,sizeof row);
        }
    }
    void editScreen(){
        const char *names[]={"","City, country","Postal code, country","Latitude, longitude","Device name","WAQI API token","Data.gov.in API key"};
        control(22,64,126,42,"< Back");print(166,94,names[int(editor)],title,text);
        if(secretEditor()){
            box(28,116,636,74,12,card);
            control(676,116,96,74,"Clear");
            const size_t n=strlen(draft);
            if(!n)print(44,151,"Enter your key",nav,dim);
            else if(width(draft,nav)<=600)print(44,151,draft,nav,text);
            else keyLines(draft,44,130,600);
            char length[28];snprintf(length,sizeof length,"%u / 160 characters",unsigned(n));
            right(768,415,length,small,dim);
            fit(30,415,customStatus[0]?customStatus:"Edit or clear the key · Save when done",small,customStatus[0]?gold:dim,530);
            print(30,441,"Use 123 for digits and symbols. Keys remain visible on this device.",small,dim);
        }else{
            box(28,116,744,51,12,card);
            fit(44,149,draft[0]?draft:editor==Editor::City?"New Delhi, India":editor==Editor::Postal?"110001, India":editor==Editor::Coordinates?"28.61, 77.21":"Daud Air Monitor",nav,draft[0]?text:dim,712);
            fit(30,187,customStatus[0]?customStatus:editor==Editor::Name?"Up to 32 characters":editor==Editor::Coordinates?"Use a comma between numbers":"Use a comma before the country",small,customStatus[0]?gold:dim,740);
        }
        Spot keys[40];int n=spots(keys,40);
        for(int i=0;i<n;i++){
            const Spot &k=keys[i];bool on=k.act==ACT_JOIN||(k.act==ACT_SHIFT&&shift);
            box(k.x,k.y,k.w,k.h,10,on?mint:track);
            char ch[2]={k.ch,0};if(shift&&ch[0]>='a'&&ch[0]<='z')ch[0]-=32;
            center(k.x+k.w/2,k.y+29,k.act==ACT_JOIN?(editor==Editor::Name||editor==Editor::Coordinates||secretEditor()?"Save":"Search"):k.label?k.label:ch,nav,on?dark:text);
        }
    }
    void catalogScreen(){
        control(22,64,126,42,"< Location");
        print(166,94,catalog.kind==outdoors::Query::Geocode?"Location results":"AQI stations",title,text);
        if(catalog.busy){center(400,238,"Searching online...",title,mint);center(400,270,"Indoor monitoring continues.",body,dim);return;}
        if(!catalog.count){fit(35,210,catalog.message[0]?catalog.message:"No results",nav,gold,730);return;}
        if(catalog.kind==outdoors::Query::Geocode){
            for(int i=0;i<catalog.count;i++){
                int y=116+i*47;const auto &g=catalog.places[i];box(16,y,768,43,11,card);
                fit(30,y+27,g.city,nav,text,355);char rest[90];snprintf(rest,sizeof rest,"%s%s%s",g.region,g.region[0]&&g.country[0]?", ":"",g.country);
                fit(406,y+27,rest,small,dim,345);right(768,y+27,">",nav,mint);
            }
        }else for(int i=0;i<catalog.count;i++){
            int y=116+i*47;const auto &g=catalog.stations[i];box(16,y,768,43,11,card);
            fit(30,y+27,g.name,nav,text,490);char details[45];if(!isfinite(g.km))snprintf(details,sizeof details,"City match · %d min",g.age);else if(g.age>=0)snprintf(details,sizeof details,"%.1f km · %d min",double(g.km),g.age);else snprintf(details,sizeof details,"%.1f km",double(g.km));
            right(743,y+27,details,small,dim);right(768,y+27,">",nav,mint);
        }
    }
    void locationScreen(const Link &net){
        using namespace deviceprefs;const auto &p=custom.location;
        if(editor!=Editor::None){editScreen();return;}if(showCatalog){catalogScreen();return;}
        settingHead("Location",customSaveError?"Save failed":nullptr);
        const char *labels[]={"Automatic","City / country","Postal code","Coordinates"};
        for(int i=0;i<4;i++)control(16+i*194,116,i==3?186:184,42,labels[i],i==0&&p.automatic);
        char where[110];snprintf(where,sizeof where,"%s%s%s",p.automatic?(net.out.place[0]?net.out.place:"Finding location"):p.city,!p.automatic&&p.country[0]?", ":"",p.automatic?"":p.country);
        box(16,168,768,42,11,card);fit(30,195,where,nav,text,560);
        right(768,195,p.automatic?"Approximate IP":"Manual",small,mint);
        print(24,235,"Outdoor AQI source",nav,text);
        control(16,244,248,42,"Nearest station",p.source==Source::Nearest);
        control(276,244,248,42,"Choose station",p.source==Source::Station);
        control(536,244,248,42,p.api.model?"Model only":"Model disabled",p.source==Source::Model);
        const char *source=p.source==Source::Station?p.station:p.source==Source::Model?"Open-Meteo / CAMS":"Nearest available station";
        fit(24,307,source,small,dim,740);
        print(24,335,"Outdoor refresh",nav,text);
        char interval[22];snprintf(interval,sizeof interval,"%u min",unsigned(p.refresh));
        control(260,314,67,38,"-");center(390,340,interval,nav,mint);control(453,314,67,38,"+");
        control(536,314,248,38,"Refresh now");
        const char *msg=customStatus[0]?customStatus:!net.up||net.direct?"Home Wi-Fi required for outdoor data.":"Station readings may update less often than polling.";
        fit(24,386,msg,small,customStatus[0]?gold:dim,746);
    }
    void apiScreen(const Link &net){
        if(editor!=Editor::None){editScreen();return;}
        const auto &k=custom.location.api;const auto &o=net.out;
        settingHead("API Keys",apiSaveError?"Save failed":nullptr);
        for(int i=0;i<2;i++){
            bool india=i==1,has=india?k.hasCpcb():k.hasWaqi();
            int y=115+i*122;box(16,y,768,118,13,card);
            print(32,y+25,india?"Data.gov.in (CPCB)":"WAQI token",nav,text);
            bool fresh=has&&(india?o.hasIndia()&&o.indiaFeed==outdoors::Feed::Station:o.hasUs()&&o.feed==outdoors::Feed::Station);
            const char *status=!has?"Not configured":fresh?"Station live":
                !options.wifi?"Wi-Fi off":!net.up||net.direct?"Join home Wi-Fi":
                india&&o.indiaNote[0]?o.indiaNote:!india&&o.details[0]?o.details:"Checking provider...";
            fit(32,y+45,status,small,fresh?mint:has?gold:dim,370);
            control(409,y+7,166,37,has?"Edit key":"Enter key");
            control(585,y+7,180,37,clearConfirm==i?"Confirm remove":"Remove",clearConfirm==i);
            if(has)keyLines(india?k.cpcb:k.waqi,32,y+65,732);
            else print(32,y+78,"No saved key",small,dim);
        }
        box(16,363,768,47,13,card);print(32,393,"Allow estimated outdoor AQI (Open-Meteo)",nav,text);
        switchPill(696,370,k.model);
        control(16,420,248,45,k.active()?"Test / refresh":"Add a provider first");
        fit(280,436,apiSaveError?"Flash save failed. Retry changing the key.":k.active()?"Station first · estimates only if enabled":"Indoor-only mode · add a provider",small,apiSaveError?gold:dim,490);
        fit(280,459,k.hasCpcb()&&o.indiaNote[0]&&net.up&&!net.direct?o.indiaNote:"Saved keys are visible on this device.",small,k.hasCpcb()&&o.indiaNote[0]?gold:dim,490);
    }
    void measurementsScreen(){
        settingHead("Measurements");
        box(16,116,768,78,15,card);print(34,148,custom.location.api.forceUS()?"AQI scale (WAQI only)":"Indoor AQI scale",nav,text);
        control(286,126,231,54,custom.location.api.forceUS()?"India unavailable":"India (CPCB)",!usa);control(534,126,231,54,"US (EPA)",usa);
        box(16,205,768,78,15,card);print(34,238,"Temperature unit",nav,text);
        control(286,215,231,54,"Celsius",!custom.fahrenheit);control(534,215,231,54,"Fahrenheit",custom.fahrenheit);
        box(16,294,768,81,15,card);print(34,324,"Indoor temperature offset",nav,text);
        print(34,352,"Calibration in °C",small,dim);
        char off[25];snprintf(off,sizeof off,"%+.1f°C",double(custom.offset()));
        control(438,311,70,45,"-");center(586,340,off,title,mint);control(666,311,70,45,"+");
        center(400,403,"Offset affects indoor temperature only. Raw sensor samples are retained.",small,dim);
    }
    void personalizationScreen(){
        if(editor!=Editor::None){editScreen();return;}
        settingHead("Personalization",customSaveError?"Save failed":nullptr);
        box(16,116,768,68,15,card);print(34,156,"Startup artwork",title,text);switchPill(696,134,custom.splash);
        box(16,195,768,78,15,card);print(34,235,"Splash duration",title,text);
        char secs[18];snprintf(secs,sizeof secs,"%u sec",unsigned(custom.splashSeconds));
        control(438,211,70,45,"-");center(586,240,secs,title,mint);control(666,211,70,45,"+");
        box(16,283,768,94,15,card);print(34,317,"Device name",nav,dim);fit(34,351,custom.name,title,text,525);
        control(613,305,150,50,"Edit");
        center(400,403,"Changes to artwork take effect on the next restart.",small,dim);
    }
    void aboutScreen(){
        settingHead("About");box(16,116,462,284,18,card);splash::drawScaled(pix,22,123,450,270);
        box(488,116,296,284,18,card);
        print(508,143,"Created by",small,dim);print(508,176,deviceprefs::author,title,text);
        fill(508,192,256,1,border);print(508,216,"Software version",small,dim);
        print(508,264,deviceprefs::version,gauge,mint);
        char build[45];snprintf(build,sizeof build,"Build: %s",__DATE__);print(508,291,build,small,dim);
        fill(508,307,256,1,border);print(508,333,"Waveshare ESP32-S3",nav,text);
        print(508,355,"4.3-inch LCD · 800 x 480",small,dim);print(508,383,"Sensirion SEN66",nav,text);
    }
    void diagnosticsScreen(const Link &net,Time now){
        settingHead("Device",customSaveError?"Save failed":"14 MHz LCD");
        box(16,116,768,207,16,card);
        char uptime[25],ram[32],psram[32],sen[60];
        snprintf(uptime,sizeof uptime,"%lu h %lu min",(unsigned long)(now/3600000),(unsigned long)((now/60000)%60));
        snprintf(ram,sizeof ram,"%lu / %lu KB free",freeHeap/1024,totalHeap/1024);
        snprintf(psram,sizeof psram,"%lu / %lu KB free",freePsram/1024,totalPsram/1024);
        if(sensorCurrent)snprintf(sen,sizeof sen,"%lu s ago · flags 0x%lX",sensorAge,(unsigned long)sensorFlags);
        else if(sensorSeen)snprintf(sen,sizeof sen,"Stale · %lu s ago",sensorAge);
        else snprintf(sen,sizeof sen,"Waiting for valid data");
        const char *keys[]={"Firmware","Uptime","Internal RAM","PSRAM","SEN66 last reading","Network"};
        const char *values[]={deviceprefs::version,uptime,ram,psram,sen,net.up?(net.direct?"Direct Wi-Fi":"Home Wi-Fi"):"Offline"};
        for(int i=0;i<6;i++){int y=140+i*34;print(34,y,keys[i],small,dim);fit(330,y,values[i],nav,i==4&&!sensorCurrent?gold:text,430);}
        if(restartConfirm){control(16,337,379,55,"Cancel");control(405,337,379,55,"Confirm restart",true);}
        else {control(16,337,379,55,"About");control(405,337,379,55,"Restart device");}
        center(400,410,restartConfirm?"Settings are retained. Monitoring pauses during restart.":"Sensor, display and network diagnostics",small,dim);
    }
    bool tapExtras(int x,int y,Link *link){
        using namespace deviceprefs;
        if(editor!=Editor::None)return tapEditor(x,y);
        if(pane==SettingsPane::Location && showCatalog){
            if(x>=22&&x<148&&y>=64&&y<106){showCatalog=false;return true;}
            if(x>=16&&x<784&&y>=116&&y<398&&(y-116)%47<43)return chooseCatalog((y-116)/47);
            return false;
        }
        if(x>=22&&x<148&&y>=64&&y<106){backSettings();return true;}
        if(pane==SettingsPane::ApiKeys){
            if(y>=115&&y<355){
                int i=(y-115)/122,base=115+i*122;
                if(y>=base+7&&y<base+44){
                    if(x>=409&&x<575){beginEditor(i?Editor::CpcbKey:Editor::WaqiKey);return true;}
                    if(x>=585&&x<765){if(i?custom.location.api.hasCpcb():custom.location.api.hasWaqi()){
                        if(clearConfirm==i)clearApiKey(i==1);else clearConfirm=i;}return true;}
                }
            }
            if(y>=363&&y<410){setModeled(!custom.location.api.model);return true;}
            if(y>=420&&y<465&&x>=16&&x<264){if(custom.location.api.active())refreshOutdoor=true;return true;}
            return false;
        }
        if(pane==SettingsPane::Location){
            auto &p=custom.location;
            if(y>=116&&y<158&&x>=16&&x<784){
                int i=(x-16)/194;
                if(i==0){p.automatic=true;p.unpin();locationDirty=customDirty=true;customStatus[0]=0;}
                else beginEditor(i==1?Editor::City:i==2?Editor::Postal:Editor::Coordinates);
                return true;
            }
            if(y>=244&&y<286){
                if(x>=16&&x<264){p.unpin();locationDirty=customDirty=true;return true;}
                if(x>=276&&x<524){if(p.api.hasWaqi()||p.api.hasCpcb())requestQuery(outdoorUS()?outdoors::Query::USStations:outdoors::Query::IndiaStations);else snprintf(customStatus,sizeof customStatus,"Add a station key in Outdoor Data > API Keys.");return true;}
                if(x>=536&&x<784){if(p.api.model){p.source=Source::Model;locationDirty=customDirty=true;}else snprintf(customStatus,sizeof customStatus,"Enable modeled AQI in Outdoor Data > API Keys first.");return true;}
            }
            if(y>=314&&y<352){
                if(x>=536&&x<784){refreshOutdoor=true;snprintf(customStatus,sizeof customStatus,"Refresh requested.");return true;}
                const uint8_t steps[]={1,5,10,15,30,60};int k=0;while(k<5&&steps[k]<p.refresh)++k;
                if(x>=260&&x<327){if(k>0)--k;p.refresh=steps[k];locationDirty=customDirty=true;return true;}
                if(x>=453&&x<520){if(k<5)++k;p.refresh=steps[k];locationDirty=customDirty=true;return true;}
            }
        }else if(pane==SettingsPane::Measurements){
            if(y>=126&&y<180){if(!custom.location.api.forceUS()&&((x>=286&&x<517&&usa)||(x>=534&&x<765&&!usa)))toggleScale=true;return true;}
            if(y>=215&&y<269&&x>=286&&x<765){custom.fahrenheit=x>=534;customDirty=true;return true;}
            if(y>=311&&y<356&&((x>=438&&x<508)||(x>=666&&x<736))){custom.offsetTenths=int16_t(hi(-100,lo(100,custom.offsetTenths+(x<508?-5:5))));customDirty=true;return true;}
        }else if(pane==SettingsPane::Personalization){
            if(y>=116&&y<184&&x>=665&&x<784){custom.splash=!custom.splash;customDirty=true;return true;}
            if(y>=211&&y<256&&((x>=438&&x<508)||(x>=666&&x<736))){custom.splashSeconds=uint8_t(hi(1,lo(10,int(custom.splashSeconds)+(x<508?-1:1))));customDirty=true;return true;}
            if(y>=283&&y<377&&x>=16&&x<784){beginEditor(Editor::Name);return true;}
        }else if(pane==SettingsPane::Device && y>=337&&y<392){
            if(x>=16&&x<395){if(restartConfirm)restartConfirm=false;else openSettings(SettingsPane::About);return true;}
            if(x>=405&&x<784){if(restartConfirm){restartRequest=true;restartConfirm=false;}else restartConfirm=true;return true;}
        }
        return false;
    }
