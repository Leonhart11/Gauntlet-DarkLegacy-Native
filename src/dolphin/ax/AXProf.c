/* dolphin/ax/AXProf.c: 0x800EFC68-0x800EFCB0. From sabishii-bit's Gauntlet decomp (dolphin/ax/AXProf.c), names mapped to this project's symbols. */
#include <types.h>
#include <dolphin/ax.h>

#include <__ax.h>

static AXPROFILE* __AXProfile;
static u32 __AXMaxProfiles;
static u32 __AXCurrentProfile;
static u32 __AXProfileInitialized;

AXPROFILE* __AXGetCurrentProfile(void)
{
    AXPROFILE* profile;

    if (__AXProfileInitialized != 0U) {
        profile = &__AXProfile[__AXCurrentProfile];
        __AXCurrentProfile += 1;
        __AXCurrentProfile %= __AXMaxProfiles;
        return profile;
    }
    return 0;
}
