#ifndef GAME_UI_MESSAGE_H
#define GAME_UI_MESSAGE_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* On-screen help messages (Xbox TUTORIAL.OBJ counterpart; see message.c). */
extern void *gMsgBoxes[4];
extern int gMsgIndex;
extern int gMsgDescCount;
extern int gCurrentMessage;
extern int gMessageActive;
extern int gMessageState;
extern int gMessageTimer;
extern int gMessageDelay;
extern int gMessageDelayIndex;
extern int gMessageValue;
extern int gMessageTextArg;
extern int gMessageFontFlags;
extern int gMessageCenterX;
extern int gMessageCenterY;
extern int gCurWorld;

void msgInit(void);
int msgPost(int msg, int player, void *pos);
void msgUpdate(void);
void write_text(void);
int msg_width(int unused, int msg);
int help_displayed(int msg, int player);
s32 pbDiagExit(void);

#ifdef __cplusplus
}
#endif

#endif
