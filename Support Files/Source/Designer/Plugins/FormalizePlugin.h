/* Formalize Designer plugin interface (.fdpi = a Windows DLL renamed).
 * Stable C ABI: only add fields at the end and bump FZ_PLUGIN_API.
 *
 * A plugin exports:
 *   int  fz_plugin_init(const FzHost* host, FzPluginInfo* info);   // return 1 = OK
 *   void fz_plugin_event(const char* name, const char* data);       // optional
 *   void fz_plugin_shutdown(void);                                  // optional
 *
 * Events: "start", "document.changed", "selection.changed", "tool.changed",
 * "saved", "loaded", "export.before", "export.after", "command" (data = command id),
 * "timeline.changed", "idle".
 */
#ifndef FORMALIZE_PLUGIN_H
#define FORMALIZE_PLUGIN_H

#define FZ_PLUGIN_API 1

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FzPluginInfo {
    char name[64];
    char description[256];
    int api;                 /* set to FZ_PLUGIN_API */
} FzPluginInfo;

typedef struct FzHost {
    int api;
    void (*log)(const char* text);
    /* The whole document as Formalize Project File JSON (valid until the next call). */
    const char* (*document_json)(void);
    /* Replaces the document; one undo step with this label. Returns 1 on success. */
    int (*set_document_json)(const char* json, const char* label);
    /* Selected element IDs, comma separated. */
    const char* (*selection)(void);
    void (*select)(const char* idsCommaSeparated);
    /* Sets one property of an element ("@name", "@visible", "@stack" or any key). */
    int (*set_property)(const char* id, const char* key, const char* value);
    const char* (*get_property)(const char* id, const char* key);
    void (*commit)(const char* undoLabel);
    void (*undo)(void);
    void (*redo)(void);
    void (*refresh)(void);
    const char* (*support_path)(void);     /* UTF-8 "...\Support Files" */
    /* Adds a command to the Utilities menu; the plugin gets a "command" event with the id. */
    void (*add_command)(const char* id, const char* label);
    void (*status)(const char* text);
} FzHost;

typedef int (*FzPluginInitFn)(const FzHost*, FzPluginInfo*);
typedef void (*FzPluginEventFn)(const char*, const char*);
typedef void (*FzPluginShutdownFn)(void);

#ifdef __cplusplus
}
#endif

#endif
