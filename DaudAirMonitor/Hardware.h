#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include <driver/gpio.h>
#include <esp_lcd_panel_rgb.h>
#include <esp_lcd_panel_ops.h>
#include "Screen.h"
#if !defined(CONFIG_IDF_TARGET_ESP32S3)
#error "Select ESP32S3 Dev Module, with 16MB flash and OPI PSRAM."
#endif

namespace board {
using room::Time;
inline Time clockMs() { return static_cast<Time>(esp_timer_get_time()) / 1000; }
inline bool writeOne(uint8_t addr,uint8_t byte) {
    Wire.beginTransmission(addr);
    Wire.write(byte);
    return Wire.endTransmission()==0;
}
inline bool writeReg(uint8_t addr,uint16_t reg,bool clear=false) {
    Wire.beginTransmission(addr);
    Wire.write(uint8_t(reg>>8)); Wire.write(uint8_t(reg));
    if(clear) Wire.write(uint8_t(0));
    return Wire.endTransmission()==0;
}
inline bool readBytes(uint8_t addr,uint8_t *dest,size_t n) {
    if (Wire.requestFrom(addr,n)!=n) {while(Wire.available()) Wire.read();return false;}
    for(size_t i=0;i<n;++i) dest[i]=uint8_t(Wire.read());
    return true;
}
struct Touch {
    uint8_t address=0;
    bool down=false, fired=false, cancelled=false;
    int startX=0,startY=0;
    Time pressedAt=0,requiredMs=0;
    Time lastPoll=0,lastSeen=0;
    bool readAt(uint8_t a,uint16_t reg,uint8_t *dst,size_t n) {
        Wire.beginTransmission(a);
        Wire.write(uint8_t(reg>>8)); Wire.write(uint8_t(reg));
        return Wire.endTransmission(false)==0 && readBytes(a,dst,n);
    }
    bool detect() {
        uint8_t product[4];
        for(uint8_t a : {0x5d,0x14}) {
            if(readAt(a,0x8140,product,4) && product[0]=='9') {
                address=a;
                Serial.printf("Touch at 0x%02X, ID %.4s\n",a,(const char*)product);
                return true;
            }
        }
        Serial.println("Touch not detected. Use the serial menu 1-4.");
        return false;
    }
    // GT911 new-data reports are sampled continuously during contact.
    // A dashboard action requires 500 ms of uninterrupted, stationary contact.
    void release(){down=fired=cancelled=false;}
    bool poll(Time now,int &x,int &y,Time holdMs=0) {
        if(!address||now-lastPoll<28)return false;
        lastPoll=now;
        uint8_t b[6];
        if(!readAt(address,0x814e,b,sizeof b)||!(b[0]&0x80)){
            if(down&&now-lastSeen>150)release();
            return false;
        }
        writeReg(address,0x814e,true);
        int points=b[0]&15;
        if(!points||points>5){release();return false;}
        int u=b[2]+256*b[3],v=b[4]+256*b[5];
        x=settings::SWAP_XY?v:u;y=settings::SWAP_XY?u:v;
        if(settings::MIRROR_X)x=799-x;
        if(settings::MIRROR_Y)y=479-y;
        if(x<0||x>=800||y<0||y>=480){if(down)cancelled=true;return false;}
        if(down&&now-lastSeen>150)release();
        lastSeen=now;
        if(!down){down=true;pressedAt=now;requiredMs=holdMs;startX=x;startY=y;fired=false;cancelled=false;}
        if(points!=1||abs(x-startX)>16||abs(y-startY)>16)cancelled=true;
        if(fired||cancelled||now-pressedAt<requiredMs)return false;
        fired=true;x=startX;y=startY;return true;
    }
};
struct Display {
    esp_lcd_panel_handle_t lcd=nullptr;
    uint16_t *stage=nullptr;
    bool lit=false;
    bool begin(Touch &touch) {
        // CH422G: each control byte has its own 7-bit address.
        // Keep SD deselected. Hold GT911 INT low through reset to select 0x5D.
        pinMode(4,OUTPUT); digitalWrite(4,LOW);
        bool ok=writeOne(0x24,0x01) && writeOne(0x38,0x10);
        delay(100);
        ok=writeOne(0x38,0x1a) && ok; // release touch and LCD resets, lamp off
        delay(60);pinMode(4,INPUT);delay(100);
        if(!ok) {Serial.println("CH422G not responding. Check the I2C bus.");return false;}
        touch.detect();
        if(!psramFound()) {Serial.println("Enable OPI PSRAM in Tools and re-upload.");return false;}
        esp_lcd_rgb_panel_config_t cfg={};
        cfg.clk_src=LCD_CLK_SRC_DEFAULT;
        cfg.data_width=16; cfg.num_fbs=1;
        cfg.flags.fb_in_psram=1;
        cfg.bounce_buffer_size_px=800*10;
        cfg.disp_gpio_num=GPIO_NUM_NC; // The CH422G handles display enable.
        cfg.pclk_gpio_num=GPIO_NUM_7;
        cfg.vsync_gpio_num=GPIO_NUM_3;
        cfg.hsync_gpio_num=GPIO_NUM_46;
        cfg.de_gpio_num=GPIO_NUM_5;
        // RGB565, low to high bit. These are GPIOs on the original 4.3 only.
        static constexpr gpio_num_t pins[16]={
            GPIO_NUM_14, GPIO_NUM_38, GPIO_NUM_18, GPIO_NUM_17, GPIO_NUM_10,
            GPIO_NUM_39, GPIO_NUM_0,  GPIO_NUM_45, GPIO_NUM_48, GPIO_NUM_47, GPIO_NUM_21,
            GPIO_NUM_1,  GPIO_NUM_2,  GPIO_NUM_42, GPIO_NUM_41, GPIO_NUM_40
        };
        for(int i=0;i<16;++i) cfg.data_gpio_nums[i]=pins[i];
        auto &t=cfg.timings;
        t.h_res=800; t.v_res=480; t.pclk_hz=settings::PIXEL_CLOCK_HZ;
        t.hsync_pulse_width=4; t.hsync_back_porch=8; t.hsync_front_porch=8;
        t.vsync_pulse_width=4; t.vsync_back_porch=8; t.vsync_front_porch=8;
        t.flags.pclk_active_neg=1;
        esp_err_t rc=esp_lcd_new_rgb_panel(&cfg,&lcd);
        if(rc==ESP_OK) rc=esp_lcd_panel_reset(lcd);
        if(rc==ESP_OK) rc=esp_lcd_panel_init(lcd);
        if(rc!=ESP_OK) {Serial.printf("LCD init failed: %s\n",esp_err_to_name(rc));return false;}
        stage=(uint16_t*)heap_caps_malloc(800*480*sizeof(uint16_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        if(!stage) {Serial.println("Could not allocate the PSRAM drawing buffer.");return false;}
        Serial.println("LCD driver ready, 800x480 RGB565.");
        return true;
    }
    // CH422G EXIO2 is the backlight enable, not a PWM output.
    // Preserve the LCD/touch reset releases and SD deselect bits exactly.
    bool setBacklight(bool on) {
        if(!lcd || !stage) return false;
        if(lit==on) return true;
        if(!writeOne(0x38,on?0x1e:0x1a)) return false;
        lit=on;
        return true;
    }
    void show() {
        if(!stage) return;
        esp_err_t rc=esp_lcd_panel_draw_bitmap(lcd,0,0,800,480,stage);
        if(rc!=ESP_OK) {Serial.printf("LCD update: %s\n",esp_err_to_name(rc));return;}
        if(!lit) setBacklight(true);
    }
};
// SEN66, datasheet v1.0 sections 4.8 and 4.9. All requests stay at 100 kHz.
// Wait for the sensor between transactions without blocking the touch or HTTP tasks.
struct Sensor {
    static constexpr uint8_t address=0x6b;
    enum Phase { START, POLL, READY, VALUES, STATUS } phase=START;
    Time due=0, lastFrame=0, nextStatus=0;
    unsigned misses=0;
    bool get(uint16_t *words,int count) {
        uint8_t frame[27];
        return count>0 && count<=9 && readBytes(address,frame,count*3) &&
               room::unpack(frame,count*3,words,count);
    }
    bool retry(room::Model &data,Time now) {
        if(phase==START || ++misses>=3 || now-lastFrame>5000) {
            if(data.valid || !strcmp(data.idle,"Starting"))
                Serial.println("No valid SEN66 response at 0x6B. Retrying. Check supply and SDA/SCL.");
            data.clear("No sensor"); data.flags=0;
            phase=START;due=now+3000;misses=0;return true;
        }
        phase=POLL;due=now+350;return false;
    }
    bool tick(room::Model &data,Time now) {
        if(now<due) return false;
        uint16_t w[9];
        switch(phase) {
        case START:
            // No forced calibration or factory reset. If already running after an
            // MCU reset, the SEN66 ignores the redundant start and keeps sampling.
            if(!writeReg(address,0x0021)) return retry(data,now);
            Serial.println("SEN66 0x6B acknowledged. Waiting for measurements.");
            data.clear("Starting"); data.flags=0;
            lastFrame=now;nextStatus=now+1500;phase=POLL;due=now+1150;return true;
        case POLL:
            if(now-lastFrame>5500 || !writeReg(address,0x0202)) return retry(data,now);
            phase=READY;due=now+26;return false;
        case READY:
            if(!get(w,1)) return retry(data,now);
            if(!(w[0]&1)) {phase=POLL;due=now+140;return false;}
            if(!writeReg(address,0x0300)) return retry(data,now);
            phase=VALUES;due=now+26;return false;
        case VALUES:
            if(!get(w,9)) return retry(data,now);
            lastFrame=now;misses=0; data.accept(now,room::decode(w));
            if(now>=nextStatus && writeReg(address,0xd206)) {
                phase=STATUS;due=now+26;nextStatus=now+10000;
            } else {phase=POLL;due=now+800;}
            return true;
        case STATUS:
            phase=POLL;due=now+750;
            if(get(w,2)) {
                uint32_t flags=(uint32_t(w[0])<<16)|w[1];
                if(flags!=data.flags) {
                    Serial.printf("SEN66 device status 0x%08lX\n",(unsigned long)flags);
                    data.flags=flags; return true;
                }
            }
            return false;
        }
        return false;
    }
};
}