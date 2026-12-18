/* Better Controls - F10 settings page and the Buttons tab. */
#ifndef GC_PAGE_H
#define GC_PAGE_H
#include <windows.h>
#include "bindings.h"

void gc_page_init(HMODULE hearthCore, const GcBindings *initial, const wchar_t *configDir);
void gc_page_poll(void);   /* every frame: saves changed settings */

#endif
