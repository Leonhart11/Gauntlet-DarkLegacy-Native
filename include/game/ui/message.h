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
int msgPost(int arg0, int arg1, void *arg2);
void msgUpdate(void);
void msgDraw(void);
int msgWidth(int unused, int arg1);
int msgWorldFlags(int arg0, int arg1);
s32 pbDiagExit(void);

#ifdef __cplusplus
}
#endif

#endif
