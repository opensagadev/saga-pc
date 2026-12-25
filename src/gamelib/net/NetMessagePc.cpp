#include <new>
#include "gamelib/net/NetMessagePc.h"
#include "gamelib/util/gamelib_util_types.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

/* The network message pool. */

void NetMessagePoolError(void) {
    theNetSessionManager->SetMessagePoolError();
}

extern "C" void fun_0060f2e0() {
}

NETMESSAGE::MessagePool NETMESSAGE::sm_poolMessageData;
