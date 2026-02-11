#ifndef WEBOTA_H
#define WEBOTA_H

#ifdef ARDUINO_ARCH_ESP8266
#include <ESP8266WebServer.h>
ESP8266WebServer otaServer(80);
#else
#include <WebServer.h>
WebServer otaServer(80);
#endif

#include <Update.h>

extern bool busy;

const char otaUploadPage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html><head><title>ESPAltherma OTA</title>
<style>
body{font-family:sans-serif;text-align:center;margin-top:50px}
h1{color:#333}
form{display:inline-block;margin-top:20px}
input[type=file]{margin:10px 0}
input[type=submit]{padding:10px 20px;font-size:16px;cursor:pointer}
#prog{display:none;margin-top:20px}
#result{display:none;margin-top:30px}
</style></head>
<body>
<h1>ESPAltherma OTA Update</h1>
<form method="POST" action="/update" enctype="multipart/form-data" id="uf">
<input type="file" name="update" accept=".bin"><br>
<input type="submit" value="Upload &amp; Flash">
</form>
<div id="prog"><progress id="bar" value="0" max="100" style="width:300px"></progress><br><span id="pct">0%</span></div>
<div id="result"><h1 id="resultTitle"></h1><p id="resultMsg"></p></div>
<script>
document.getElementById('uf').addEventListener('submit',function(e){
  e.preventDefault();
  var f=new FormData(this);
  var x=new XMLHttpRequest();
  x.open('POST','/update',true);
  x.upload.addEventListener('progress',function(ev){
    if(ev.lengthComputable){
      var p=Math.round(ev.loaded/ev.total*100);
      document.getElementById('prog').style.display='block';
      document.getElementById('bar').value=p;
      document.getElementById('pct').textContent=p+'%';
    }
  });
  x.onload=function(){
    document.getElementById('uf').style.display='none';
    document.getElementById('prog').style.display='none';
    document.getElementById('result').style.display='block';
    document.getElementById('resultTitle').textContent=x.responseText;
    document.getElementById('resultMsg').textContent='Rebooting...';
  };
  x.onerror=function(){
    document.getElementById('uf').style.display='none';
    document.getElementById('prog').style.display='none';
    document.getElementById('result').style.display='block';
    document.getElementById('resultTitle').textContent='Upload failed';
    document.getElementById('resultMsg').textContent='Please try again.';
  };
  x.send(f);
});
</script>
</body></html>
)rawliteral";

void setupWebOTA() {
  otaServer.on("/update", HTTP_GET, []() {
#ifdef OTA_PASSWORD
    if (!otaServer.authenticate("admin", OTA_PASSWORD)) {
      return otaServer.requestAuthentication();
    }
#endif
    otaServer.send_P(200, "text/html", otaUploadPage);
  });

  otaServer.on("/update", HTTP_POST, []() {
    otaServer.send(200, "text/plain", Update.hasError() ? "Update FAILED" : "Update OK — rebooting");
    delay(500);
    ESP.restart();
  }, []() {
    HTTPUpload &upload = otaServer.upload();

    if (upload.status == UPLOAD_FILE_START) {
#ifdef OTA_PASSWORD
      if (!otaServer.authenticate("admin", OTA_PASSWORD)) {
        return otaServer.requestAuthentication();
      }
#endif
      busy = true;
      Serial.printf("WebOTA: starting update: %s\n", upload.filename.c_str());
      if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
        Update.printError(Serial);
      }
    } else if (upload.status == UPLOAD_FILE_WRITE) {
      if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
        Update.printError(Serial);
      }
    } else if (upload.status == UPLOAD_FILE_END) {
      if (Update.end(true)) {
        Serial.printf("WebOTA: update OK (%u bytes)\n", upload.totalSize);
      } else {
        Update.printError(Serial);
      }
    }
  });

  otaServer.begin();
  Serial.println("WebOTA ready on http://<IP>/update");
}

void webOTALoop() {
  otaServer.handleClient();
}

#endif
