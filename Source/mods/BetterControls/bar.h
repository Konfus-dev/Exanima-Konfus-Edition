/* Better Controls - the controls bar. */
#ifndef GC_BAR_H
#define GC_BAR_H

void gc_bar_init(void);     /* registers the bar with the overlay */
void gc_bar_hidden(void);   /* the bar isn't drawn this frame: let Hearth's messages move back up */

#endif
