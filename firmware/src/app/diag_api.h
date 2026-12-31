// Diagnostic detaille (JSON), lu par l'appli PC
#pragma once

void handleDiag() {
  const diag::Heap h = diag::snap();
  JsonDocument d;
  d["version"] = FW_VERSION;
  d["uptime"]  = millis() / 1000;
  d["heap"]["free"]       = h.freeB;
  d["heap"]["maxBlock"]   = h.maxBlk;
  d["heap"]["minFree"]    = h.minFree;
  d["heap"]["total"]      = ESP.getHeapSize();
  d["heap"]["fragPct"]    = diag::fragPct(h);
  d["heap"]["worstBlock"] = diag::hist().worstBlk;
  d["heap"]["leakSuspected"] = diag::leakSuspected();
  d["flash"]["sketch"]     = sketchSize();
  d["flash"]["freeSketch"] = ESP.getFreeSketchSpace();
  d["flash"]["chip"]       = ESP.getFlashChipSize();
  d["buffers"]["cover"] = coverLen;
  d["buffers"]["big"]   = bigLen;
  d["buffers"]["icon"]  = iconLen;
  d["cover"]["fails"]   = coverFails;
  d["cover"]["failId"]  = coverFailId;
  d["sd"]["enabled"] = cfg.sdCache;
  d["sd"]["ok"]      = sdOk;
  d["sd"]["sizeMB"]  = sdSizeMB;
  d["sd"]["files"]   = sdCount;
  JsonArray hf = d["history"]["free"].to<JsonArray>();
  JsonArray hb = d["history"]["maxBlock"].to<JsonArray>();
  for (int i = 0; i < diag::hist().n; i++) { hf.add(diag::histFree(i)); hb.add(diag::histMaxBlk(i)); }
  String out;
  serializeJson(d, out);
  server.send(200, "application/json", out);
}
