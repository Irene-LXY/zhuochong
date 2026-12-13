#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <Wire.h>
#include <esp_system.h>
#include "board_pins.h"
#include "network_flow.h"
#include "portal.h"
#ifdef DESKPET_CATMATE
#include "catmate/app.h"
bool uiReady = false;
#endif
#ifdef DESKPET_BOARD_SIM
#include "board_sim/cli.h"
#endif

struct Credentials { uint32_t magic; char ssid[33]; char password[65]; };
constexpr uint32_t CONFIG_MAGIC = 0x44505431;
Credentials stored{}, candidate{}, connectionTarget{};
NetworkFlow flow;
WebServer server(80);
DNSServer dns;
String lastError, apName, apPassword;
bool serverRunning=false, scanPending=false, scanReady=false;
bool pendingConnect=false, pendingProvision=false;
bool waitingDisconnect=false;
bool serialScanPending=false;
bool loadAPPassword() {
    Preferences prefs;
    if(!prefs.begin("deskpet",false))return false;
    String saved=prefs.getString("ap_key","");
    if(saved.length()!=16){
        char secret[17];
        snprintf(secret,sizeof(secret),"%08X%08X",unsigned(esp_random()),unsigned(esp_random()));
        saved=secret;
        if(prefs.putString("ap_key",saved)!=saved.length() || prefs.getString("ap_key","")!=saved){
            prefs.end();return false;
        }
    }
    prefs.end();apPassword=saved;return true;
}
bool containsNul(const String& s) {
    for(size_t i=0;i<s.length();++i)if(s[i]=='\0')return true;
    return false;
}

String jsonString(const String& s) {
    String out="\"";
    for(size_t i=0;i<s.length();++i) {
        const unsigned char c=s[i];
        if(c=='"' || c=='\\') {out+='\\';out+=char(c);}
        else if(c<0x20) {char b[7];snprintf(b,sizeof(b),"\\u%04x",c);out+=b;}
        else out+=char(c);
    }
    return out+'"';
}
void reply(int code,const String& body) {
    server.sendHeader("Cache-Control","no-store");
    server.send(code,"application/json; charset=utf-8",body);
}
bool readConfig() {
    Preferences p;
    if(!p.begin("deskpet",true)) return false;
    bool ok=p.getBytesLength("wifi")==sizeof(stored) &&
        p.getBytes("wifi",&stored,sizeof(stored))==sizeof(stored);
    p.end();
    return ok && stored.magic==CONFIG_MAGIC && stored.ssid[0] &&
        stored.ssid[32]=='\0' && stored.password[64]=='\0';
}
bool saveConfig() {
    Preferences p;
    if(!p.begin("deskpet",false)) return false;
    // One NVS blob commits the SSID/password pair together.
    bool ok=p.putBytes("wifi",&candidate,sizeof(candidate))==sizeof(candidate);
    p.end(); if(ok) stored=candidate; return ok;
}
void startAP() {
    if(apPassword.length()!=16){Serial.println("[LOG] Cannot start AP: hotspot password was not saved");return;}
    WiFi.mode(WIFI_AP_STA);
    if(!WiFi.softAP(apName.c_str(),apPassword.c_str())) {
        Serial.println("[LOG] SoftAP start failed; retry with provision command");return;
    }
    dns.start(53,"*",WiFi.softAPIP());
    if(!serverRunning) { server.begin();serverRunning=true; }
    Serial.printf("[SETUP] SSID=%s URL=http://%s\n",apName.c_str(),WiFi.softAPIP().toString().c_str());
    Serial.println("[LOG] Use ap_info to display temporary hotspot password locally");
}
void stopScan() {
    if(scanPending) WiFi.scanDelete();
    scanPending=false;scanReady=false;
}
void connectTo(const Credentials& cfg) {
    stopScan();
    connectionTarget=cfg;
    waitingDisconnect=true;
    WiFi.disconnect(false,false);
    // Start the next connection in loop only AFTER the old connection drops.
    // Otherwise a stale old DHCP address could falsely validate a bad password.
}
void dispatch(uint8_t action) {
    if(action & NetworkFlow::StartAP) startAP();
    if(action & NetworkFlow::ConnectSaved) connectTo(stored);
    if(action & NetworkFlow::SaveCandidate) {
        const bool ok=saveConfig();
        flow.saved(ok,millis());
        if(!ok)lastError="配置保存失败，请重试；原配置保留。";
        memset(&candidate,0,sizeof(candidate));
        Serial.println(ok?"[LOG] Wi-Fi tested and saved":"[LOG] NVS save failed");
    }
    if(action & NetworkFlow::CandidateFailed) {
        lastError="连接超时：请检查密码、2.4 GHz 网络、信号和路由器 DHCP。原配置未覆盖。";
        waitingDisconnect=false;WiFi.disconnect(false,false);
        memset(&candidate,0,sizeof(candidate));
    }
    if(action & NetworkFlow::CloseAP) {
        dns.stop();server.stop();serverRunning=false;
        WiFi.softAPdisconnect(true);WiFi.mode(WIFI_STA);
    }
}
void setupRoutes() {
    server.on("/",HTTP_GET,[]{server.send_P(200,"text/html; charset=utf-8",PORTAL_HTML);});
    server.on("/api/status",HTTP_GET,[]{reply(200,String("{\"state\":")+jsonString(flow.name())+",\"error\":"+jsonString(lastError)+"}");});
    server.on("/api/scan",HTTP_GET,[]{
        if(flow.state!=NetworkFlow::State::Provisioning){reply(409,"{\"error\":\"连接期间不能扫描\"}");return;}
        int n=WiFi.scanComplete();
        if(scanPending && n>=0){scanPending=false;scanReady=true;}
        if(scanPending && n==WIFI_SCAN_FAILED){scanPending=false;lastError="扫描失败，请重试";}
        if(scanReady){
            String out="{\"networks\":[";
            for(int i=0;i<n && i<30;++i){if(i)out+=',';out+="{\"ssid\":"+jsonString(WiFi.SSID(i))+",\"rssi\":"+String(WiFi.RSSI(i))+"}";}
            out+="]}";WiFi.scanDelete();scanReady=false;reply(200,out);return;
        }
        if(!scanPending){WiFi.scanDelete();int rc=WiFi.scanNetworks(true);scanPending=rc!=WIFI_SCAN_FAILED;if(!scanPending){reply(503,"{\"error\":\"扫描启动失败\"}");return;}}
        reply(202,"{\"scanning\":true}");
    });
    server.on("/api/connect",HTTP_POST,[]{
        if(pendingConnect || flow.state!=NetworkFlow::State::Provisioning){reply(409,"{\"error\":\"设备忙，请等待当前连接完成\"}");return;}
        if(scanPending){reply(409,"{\"error\":\"请等待 Wi-Fi 扫描完成\"}");return;}
        String ssid=server.arg("ssid"),password=server.arg("password");
        if(ssid.length()<1 || ssid.length()>32 || password.length()>63 || (password.length()>0 && password.length()<8) || containsNul(ssid) || containsNul(password)){reply(400,"{\"error\":\"名称需为 1–32 字节；密码为空或 8–63 字节\"}");return;}
        candidate={};candidate.magic=CONFIG_MAGIC;
        ssid.toCharArray(candidate.ssid,sizeof(candidate.ssid));
        password.toCharArray(candidate.password,sizeof(candidate.password));
        pendingConnect=true;lastError="";
        reply(202,"{\"accepted\":true}"); // Answer phone BEFORE changing STA connection.
    });
    server.onNotFound([]{server.sendHeader("Location","http://192.168.4.1/",true);server.send(302,"text/plain","");});
}
void printInfo() {
    Serial.printf("[INFO] uptime_ms=%lu reset_reason=%d\n",(unsigned long)millis(),int(esp_reset_reason()));
    Serial.printf("[INFO] model=%s flash=%u psram=%u free_psram=%u heap=%u\n",
        ESP.getChipModel(),ESP.getFlashChipSize(),ESP.getPsramSize(),ESP.getFreePsram(),ESP.getFreeHeap());
    Serial.printf("[INFO] network=%s ip=%s\n",flow.name(),WiFi.localIP().toString().c_str());
#ifdef DESKPET_CATMATE
    Serial.printf("[INFO] catmate=%s SD=disabled\n", uiReady ? "mounted" : "unavailable");
#else
    Serial.println("[INFO] LCD/PMU/buzzer/SD deliberately disabled pending electrical verification");
#endif
}
void scanI2C() {
#ifdef DESKPET_BOARD_SIM
    Serial.println("[SIM] Physical I2C disabled; use sim power or sim touch");
    return;
#else
#ifndef DESKPET_CATMATE
    Wire.begin(Board::I2cSda,Board::I2cScl,100000);Wire.setTimeOut(20);
#endif
    Serial.println("[LOG] I2C address scan (ACK only, no PMU register writes)");
    for(uint8_t a=8;a<120;++a){Wire.beginTransmission(a);if(Wire.endTransmission()==0)Serial.printf("[I2C] 0x%02X\n",a);}
#endif
}
void setup() {
    Serial.begin(115200); // No while(!Serial): boot without computer.
#ifdef DESKPET_CATMATE
    uiReady = CatMateBoard::begin();
#endif
    WiFi.persistent(false);WiFi.setAutoReconnect(false);WiFi.mode(WIFI_STA);
    char suffix[7];snprintf(suffix,sizeof(suffix),"%06X",unsigned(ESP.getEfuseMac() & 0xFFFFFF));
    apName=String("DeskPet-")+suffix;
    if(!loadAPPassword())Serial.println("[LOG] Hotspot password NVS initialization failed");
    setupRoutes();dispatch(flow.begin(readConfig(),millis()));printInfo();
#ifdef DESKPET_BOARD_SIM
    boardSimBegin();
#endif
    Serial.println("[HELP] info | provision | ap_info | scan | i2c (newline terminated)");
}
void loop() {
#ifdef DESKPET_BOARD_SIM
    boardSimTick(millis());
#endif
    if(scanPending && WiFi.scanComplete()>=0){scanPending=false;scanReady=true;}
    if(serialScanPending && !scanPending && scanReady){
        Serial.printf("[SCAN] nearby_2.4GHz_networks=%d\n",WiFi.scanComplete());
        serialScanPending=false;
    }
    if(serverRunning){dns.processNextRequest();server.handleClient();}
    if(pendingConnect){pendingConnect=false;if(flow.submit(millis()))connectTo(candidate);}
    if(pendingProvision){pendingProvision=false;waitingDisconnect=false;lastError="";stopScan();WiFi.disconnect(false,false);dispatch(flow.provision(millis()));}
    if(waitingDisconnect && WiFi.status()!=WL_CONNECTED){
        waitingDisconnect=false;
        WiFi.begin(connectionTarget.ssid,connectionTarget.password);
    }
    const bool hasIP=!waitingDisconnect && WiFi.status()==WL_CONNECTED &&
        uint32_t(WiFi.localIP())!=0 && WiFi.SSID()==String(connectionTarget.ssid);
    dispatch(flow.tick(millis(),hasIP));
#ifdef DESKPET_CATMATE
    if (CatMateBoard::poll(flow.state) &&
        flow.state != NetworkFlow::State::ConnectingCandidate &&
        flow.state != NetworkFlow::State::Saving &&
        !(flow.state == NetworkFlow::State::Provisioning && serverRunning)) {
        pendingProvision = true;
    }
#endif
    static String command;
    static bool commandOverflow=false;
#ifdef DESKPET_BOARD_SIM
    constexpr size_t commandLimit=1024;
#else
    constexpr size_t commandLimit=64;
#endif
    uint16_t serialBudget=256;
    while(Serial.available() && serialBudget--){
        char c=Serial.read();
        if(c=='\n'){
            if(commandOverflow){Serial.println("[ERROR] command too long; discarded");command="";commandOverflow=false;continue;}
            command.trim();
#ifdef DESKPET_BOARD_SIM
            if(boardSimCommand(command)){command="";continue;}
#endif
            if(command=="info")printInfo();
            else if(command=="provision")pendingProvision=true;
            else if(command=="ap_info")Serial.printf("[SETUP] %s password=%s URL=http://192.168.4.1\n",apName.c_str(),apPassword.c_str());
            else if(command=="i2c")scanI2C();
            else if(command=="scan"){
                if(flow.state==NetworkFlow::State::ConnectingCandidate || flow.state==NetworkFlow::State::ConnectingSaved || flow.state==NetworkFlow::State::Saving || scanPending)Serial.println("[SCAN] busy");
                else {WiFi.scanDelete();scanReady=false;scanPending=WiFi.scanNetworks(true)!=WIFI_SCAN_FAILED;serialScanPending=scanPending;if(!scanPending)Serial.println("[SCAN] failed");}
            }
            else Serial.println("[HELP] info | provision | ap_info | scan | i2c");
            command="";
        } else if(!commandOverflow){if(command.length()<commandLimit)command+=c;else commandOverflow=true;}
    }
    delay(5);
}
