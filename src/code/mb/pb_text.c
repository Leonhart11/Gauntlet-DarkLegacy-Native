/* code/mb/pb_text.c, .text 0x800C69E4-0x800C6A10: the pb text module's global block and the
 * pbResetText/pbInitText setters of pbg->text_p (Xbox PB_TEXT.OBJ, PS2 pb_text.c). */
#include "types.h"
#include "code/mb/pb_text.h"
#include "game/pbwindow.h"

s32 pb_global_text[2]; /* .sbss 0x803450D0 */

void pbResetText(void) {
    PBGLOBAL *p = pbg;
    if (p->text_p == NULL) {
        p->text_p = &pb_global_text;
    }
}

void pbInitText(void) {
    pbg->text_p = &pb_global_text;
}
