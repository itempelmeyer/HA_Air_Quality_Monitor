#include "web_server.h"
#include "firmware_info.h"
#include "status_json.h"
#include "web_page.h"
#include "secrets.h"
#include <Update.h>
#include <WebServer.h>
namespace { WebServer server(80);
#if defined(OTA_USERNAME) && defined(OTA_PASSWORD)
constexpr char updatePage[] PROGMEM=R"HTML(
<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Update firmware</title><body style="font:16px system-ui;max-width:36rem;margin:2rem auto;padding:0 1rem;color-scheme:light dark"><a href="/">Air Quality Monitor</a><h1>Update firmware</h1><p>Installed firmware: <strong id="installed">Checking...</strong></p><p>Select the PlatformIO <code>firmware.bin</code> built for this monitor and board.</p><form id="update"><input id="image" type="file" accept=".bin" required><button disabled>Upload and reboot</button></form><p id="candidate"></p><p id="result"></p><script>
const form=document.querySelector('#update'),result=document.querySelector('#result'),picker=document.querySelector('#image'),button=form.querySelector('button'),candidate=document.querySelector('#candidate');let device;fetch('/api/status',{cache:'no-store'}).then(r=>r.json()).then(s=>{device=s.device;document.querySelector('#installed').textContent=device.firmware_version}).catch(()=>document.querySelector('#installed').textContent='Unavailable');
picker.addEventListener('change',async()=>{button.disabled=true;candidate.textContent='';const image=picker.files[0];if(!image)return;if(!device){candidate.textContent='Could not read this monitor compatibility information.';return}const offset=288,field=32,end=offset+field*2,bytes=new Uint8Array(await image.slice(0,end).arrayBuffer());if(picker.files[0]!==image)return;const text=new TextDecoder(),product=text.decode(bytes.slice(offset,offset+field)).split('\0')[0],version=text.decode(bytes.slice(offset+field,end)).split('\0')[0];if(bytes.length!==end||bytes[0]!==0xe9||product!==device.firmware_product||!/^[A-Za-z0-9.-]{1,31}$/.test(version)){candidate.textContent='This is not compatible firmware for this Air Quality Monitor board.';return}candidate.textContent='Selected firmware: '+version;button.disabled=false});
form.addEventListener('submit',async e=>{e.preventDefault();if(button.disabled)return;const image=picker.files[0],data=new FormData();data.append('firmware',image);button.disabled=true;picker.disabled=true;result.textContent='Uploading firmware...';try{const r=await fetch('/update',{method:'POST',body:data,headers:{'X-Firmware-Size':String(image.size)}});result.textContent=await r.text();if(!r.ok)button.disabled=false}catch{result.textContent='Connection lost. Check the monitor before retrying.';button.disabled=false}finally{picker.disabled=false}});
</script></body></html>)HTML";
bool uploadActive=false,uploadComplete=false;size_t expectedUploadSize=0;char uploadVersion[FirmwareInfo::VersionCapacity]{};uint32_t rebootAt=0;
bool authorized(){return server.authenticate(OTA_USERNAME,OTA_PASSWORD);}
void receiveFirmware(){HTTPUpload& u=server.upload();switch(u.status){case UPLOAD_FILE_START:{if(uploadActive)Update.abort();uploadActive=false;uploadComplete=false;expectedUploadSize=0;uploadVersion[0]='\0';if(rebootAt||FirmwareInfo::trialPending()||!authorized()||u.name!="firmware")return;const String h=server.header("X-Firmware-Size");if(h.isEmpty()||h.length()>8)return;for(const char d:h)if(d<'0'||d>'9')return;expectedUploadSize=h.toInt();uploadActive=expectedUploadSize>0&&Update.begin(expectedUploadSize,U_FLASH);break;}case UPLOAD_FILE_WRITE:if(uploadActive&&!uploadVersion[0]&&!FirmwareInfo::readImageVersion(u.buf,u.currentSize,uploadVersion)){Update.abort();uploadActive=false;}if(uploadActive&&Update.write(u.buf,u.currentSize)!=u.currentSize){Update.abort();uploadActive=false;}break;case UPLOAD_FILE_END:uploadComplete=uploadActive&&u.totalSize==expectedUploadSize;break;case UPLOAD_FILE_ABORTED:if(uploadActive)Update.abort();uploadActive=false;uploadComplete=false;break;}}
void finishFirmware(){if(!authorized()){server.requestAuthentication();return;}if(rebootAt||FirmwareInfo::trialPending()){server.send(409,"text/plain","A reboot or firmware trial is already pending.");return;}const bool installed=uploadComplete&&uploadVersion[0]&&Update.end();if(uploadActive&&!installed)Update.abort();uploadActive=false;uploadComplete=false;if(!installed){server.send(400,"text/plain","Update rejected. Select a complete firmware.bin for this monitor and board.");return;}Serial.printf("OTA firmware %s installed; rebooting into trial\n",uploadVersion);server.send(200,"text/plain",String("Firmware ")+uploadVersion+" staged. Rebooting to validate Wi-Fi and sensor operation.");rebootAt=millis()+500;}
#endif
}
namespace WebServerApp {
void begin(){server.on("/",HTTP_GET,[]{server.send_P(200,"text/html",INDEX_HTML);});server.on("/api/status",HTTP_GET,[]{server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",StatusJson::build());});server.on("/healthz",HTTP_GET,[]{server.send(200,"text/plain","ok\n");});
#if defined(OTA_USERNAME) && defined(OTA_PASSWORD)
const char* headers[]={"X-Firmware-Size"};server.collectHeaders(headers,1);server.on("/update",HTTP_GET,[]{if(!authorized()){server.requestAuthentication();return;}server.sendHeader("Cache-Control","no-store");server.send_P(200,"text/html",updatePage);});server.on("/update",HTTP_POST,finishFirmware,receiveFirmware);
#else
server.on("/update",HTTP_GET,[]{server.send(503,"text/plain","Firmware updates are disabled. Configure OTA credentials and flash over USB to enable them.");});
#endif
server.onNotFound([]{server.send(404,"application/json","{\"error\":\"not_found\"}");});server.begin();}
void process(){server.handleClient();
#if defined(OTA_USERNAME) && defined(OTA_PASSWORD)
if(uploadActive){Update.abort();uploadActive=false;uploadComplete=false;}if(rebootAt&&static_cast<int32_t>(millis()-rebootAt)>=0)ESP.restart();
#endif
}}

