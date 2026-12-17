/* Better Controls - F10 settings page and the Buttons tab. */
#ifndef GC_PAGE_H
#define GC_PAGE_H
#include <windows.h>
#include "bindings.h"

void gc_page_init(HMODULE hearthCore, const GcBindings *initial);
void gc_page_poll(void);   /* every frame: acts on the Reset button */

#endif
