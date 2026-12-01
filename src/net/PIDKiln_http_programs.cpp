#include <LittleFS.h>
#include "net/PIDKiln_http_internal.h"

/* Filled by GET_Handle_Delete for template substitution. */
static char g_delete_name[MAX_FILENAME + 1];
static uint8_t g_delete_is_run = 0;

String Delete_parser(const String &var) {
  if (var == "DELETE_NAME")
    return html_escape_string(g_delete_name);
  if (var == "DELETE_KIND")
    return g_delete_is_run ? String("run") : String("program");
  if (var == "DELETE_FIELD")
    return g_delete_is_run ? String("run_name") : String("prog_name");
  if (var == "NAV_PROGRAMS_CLASS")
    return g_delete_is_run ? String() : String("active");
  if (var == "NAV_RUNS_CLASS")
    return g_delete_is_run ? String("active") : String();
  if (var == "NAV_PROGRAMS_CURRENT")
    return g_delete_is_run ? String() : String("aria-current=\"page\"");
  if (var == "NAV_RUNS_CURRENT")
    return g_delete_is_run ? String("aria-current=\"page\"") : String();
  return String();
}

// Handle delete - second run, post - actual deletion
//
void POST_Handle_Delete(AsyncWebServerRequest *request) {
  if (!_webAuth(request))
    return;

  /* Rely on submit button name="yes" (not the display value). */
  if (request->hasParam("yes", true)) {
    if (request->hasParam("prog_name", true)) {
      const AsyncWebParameter *p = request->getParam("prog_name", true);
      char path[64];
      snprintf(path, sizeof(path), "%s/%.*s", PRG_Directory, MAX_FILENAME,
               p->value().c_str());
      DBG dbgLog(LOG_DEBUG, "[HTTP] Removing program: %s with fpath:%s\n",
                 p->value().c_str(), path);
      if (LittleFS.exists(path)) {
        LittleFS.remove(path);
        Generate_INDEX();
      }
      request->redirect("/programs/");
      return;
    }
    if (request->hasParam("run_name", true)) {
      const AsyncWebParameter *p = request->getParam("run_name", true);
      char stem[MAX_FILENAME + 1];
      strncpy(stem, p->value().c_str(), MAX_FILENAME);
      stem[MAX_FILENAME] = '\0';
      /* Reject path separators */
      if (!strchr(stem, '/') && !strchr(stem, '\\') && stem[0]) {
        char path[64];
        snprintf(path, sizeof(path), "%s/%s.csv", RUN_Directory, stem);
        if (LittleFS.exists(path))
          LittleFS.remove(path);
        snprintf(path, sizeof(path), "%s/%s.log", RUN_Directory, stem);
        if (LittleFS.exists(path))
          LittleFS.remove(path);
        Generate_RUNS_INDEX();
      }
      request->redirect("/runs/");
      return;
    }
  }

  if (request->hasParam("run_name", true))
    request->redirect("/runs/");
  else
    request->redirect("/programs/");
}

// Handle delete - first run, get - are you sure question
//
void GET_Handle_Delete(AsyncWebServerRequest *request) {
  if (!_webAuth(request))
    return;

  DBG dbgLog(LOG_DEBUG, "[HTTP] Request type: %d\n", request->method());
  DBG dbgLog(LOG_DEBUG, "[HTTP] Request url: %s\n", request->url().c_str());

  if (!LittleFS.exists("/delete.html")) {
    request->redirect("/programs/");
    return;
  }

  if (request->hasParam("prog_name")) {
    const AsyncWebParameter *p = request->getParam("prog_name");
    strncpy(g_delete_name, p->value().c_str(), MAX_FILENAME);
    g_delete_name[MAX_FILENAME] = '\0';
    g_delete_is_run = 0;
    request->send(LittleFS, "/delete.html", String(), false, Delete_parser);
    return;
  }

  if (request->hasParam("run_name")) {
    const AsyncWebParameter *p = request->getParam("run_name");
    strncpy(g_delete_name, p->value().c_str(), MAX_FILENAME);
    g_delete_name[MAX_FILENAME] = '\0';
    g_delete_is_run = 1;
    request->send(LittleFS, "/delete.html", String(), false, Delete_parser);
    return;
  }

  DBG dbgLog(LOG_ERR, "[HTTP] Failed to find GET prog_name/run_name\n");
  request->redirect("/programs/");
}


// Load program from file to memory
//
void GET_Handle_Load(AsyncWebServerRequest *request){
char prname[MAX_FILENAME];

  if (!_webAuth(request))
    return;

  if(!request->hasParam("prog_name")){  // if no program to load - skip
    DBG dbgLog(LOG_ERR,"[HTTP] Failed to load program - no program name\n");
    request->redirect("/programs/");
    return;
  }

  const AsyncWebParameter* p = request->getParam("prog_name");
  strncpy(prname, p->value().c_str(), MAX_FILENAME - 1);
  prname[MAX_FILENAME - 1] = '\0';
  if(!Load_program(prname)){
    request->redirect("/index.html");
    Load_program_to_run();
    return;
  }else{
    DBG dbgLog(LOG_ERR,"[HTTP] Failed to load program - Load_program() failed\n");
    request->redirect("/programs/");
    return;
  }
}


// Handle prefs upload
//
