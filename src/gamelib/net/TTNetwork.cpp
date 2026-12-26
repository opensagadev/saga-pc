#include <new>
#include "MechInputTouch/MechInputTouch_types.h"
#include "editor/edlevelall.h"
#include "gameapi/edtools/edui.h"
#include "gamelib/net/NetMessagePc.h"
#include "gamelib/util/Refpack.h"
#include "gamelib/util/Utilities.h"
#include "gamelib/util/gamelib_util_types.h"
#include "globals.h"
#include "legoapi/items/collect/bolts.h"
#include "legoapi/legoapi_types.h"
#include "nu2api/nucore/NuNetEmu.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/nucore/nuvuvec.h"
#include "nu2api/nufile/nufile.h"

NetSessionManager *theNetSessionManager;

/* TTNetwork object: the TTNetwork singleton. */

extern "C" void TtNetworkNuError() {
}

SAGA_DEFINE_VUVEC_SET()

extern "C" void fun_0060e680() {
}

void NETMESSAGE::UnreadU8Copy(const u8 &value) {
    if (data != NULL) {
        read_offset--;
        PCByteCopy(data->GetItem()->GetBytes() + read_offset, &value, 1);
    }
}

inline i32 EdRegistry::GetClassCount() {
    return class_count;
}

inline NetTransporterInterface::NetTransporterInterface() {
}

inline NetTransportList::NetTransportList() {
}

inline V2Peer *V2SessionManager::GetFirstPeer() {
    return peer_list.First();
}

void TTNetwork::Shutdown() {
    if (state != 0) {
        nos.Term();
        ftp.Term();
        session_manager->Close();
        state = 0;
    }
}

TTNetwork::~TTNetwork() {
}

void TTNetwork::Display(ThingRenderData *data) {
    if (display_page == 0) {
        return;
    }
    NetSmallStats *stats = NULL;
    if (display_page == 1) {
        stats = &theNuNetEmu.packet_stats;
    }
    if (display_page == 2) {
        stats = &theNuNetEmu.raw_stats;
    }
    i32 page = 4;
    if (display_page == 3) {
        stats = session_manager->GetStats();
    }
    if (stats == NULL) {
        for (V2Peer *peer = session_manager->GetFirstPeer(); peer != NULL; peer = peer->Next()) {
            if (display_page == page++) {
                stats = peer->GetStats();
                break;
            }
        }
    }
    if (stats == NULL) {
        for (i32 i = 0; i < theRegistry.GetClassCount(); i++) {
            EdClass *cls = theRegistry.GetClass(i);
            if (cls->object_interface != NULL && display_page == page++) {
                stats = nos.class_stats[i];
                break;
            }
        }
    }
    if (stats == NULL) {
        for (NetTransportEntry *entry = clients.First(); entry != NULL; entry = entry->Next()) {
            if (display_page == page++) {
                stats = entry->GetStats();
                break;
            }
        }
    }
    if (stats != NULL) {
        stats->Draw(display_x, display_y, display_width, display_height, NetSmallStats::INFO_BYTES);
    } else {
        display_page = 1;
    }
}

NetLogFile::~NetLogFile() {
    Flush();
}

TTNetwork::TTNetwork() : state(0) {
    display_x = 0.3f;
    display_y = -0.3f;
    has_my_host_address = 0;
    connect_attempts = 0;
    display_page = 0;
    display_width = 0.5f;
    display_height = 0.3f;
}

char const *TTNetwork::GetName() {
    return "Network";
}

inline NetTransporterInterface::~NetTransporterInterface() {
}

inline NetStats *NetTransportEntry::GetStats() {
    return &stats;
}

inline NetTransporter::~NetTransporter() {
}

NetAddress::NetAddress() {
    address = 0;
}

void NetFtpManager::SetTransferId(i32 value) {
    transfer_id = value;
}

inline NetStats *V2Peer::GetStats() {
    return &stats;
}

inline V2SessionManager *V2SessionManager::GetInstance() {
    return mpSessionManager;
}

inline NetStats *V2SessionManager::GetStats() {
    return &stats;
}

inline void NetworkObjectManager::SetPushOwner(i32 value) {
    push_owner = value;
}

NetStats *NetworkObjectManager::GetClassStats(i32 class_id) {
    return class_stats[class_id];
}

void NuNetEmu::SetEmulationEnabled(u8 new_enabled) {
    enabled = new_enabled;
}

NetStats *NuNetEmu::GetRawStats() {
    return &raw_stats;
}

NuNetEmu::PackStats *NuNetEmu::GetPacketStats() {
    return &packet_stats;
}

SAGA_DEFINE_VUVEC_CONSTANTS()

void TTNetwork::Start() {
    if (state != 0) {
        return;
    }
    active_transfer = -1;
    ftp.transfer_id = -1;
    nos.SetPushOwner(-1);
    theNetSessionManager = (NetSessionManager *)V2SessionManager::GetInstance();
    session_manager = theNetSessionManager;
    frame_count = 0;
    elapsed_frames = 0;
    ftp.Init();
    nos.Init();
    session_manager->Init(NULL);
    theNetSessionManager->GetLocalAddress(&my_address);
    state = 1;
    error_count = 0;
    theNuNetEmu.enabled = 1;
    theNuNetEmu.SetConditions(NuNetEmu::CONDITIONS_NORMAL);
    refpack_init();
}

void TTNetwork::Resume() {
}

i32 TTNetwork::Suspend() {
    return 1;
}

NetAddress *TTNetwork::GetMyAddress() {
    return &my_address;
}

NetAddress *TTNetwork::GetMyHostAddress() {
    if (has_my_host_address) {
        return &my_host_address;
    }
    return NULL;
}

void TTNetwork::SetMyHostAddress(NetAddress *address) {
    my_host_address = *address;
    has_my_host_address = 1;
}

void TTNetwork::ClearMyHostAddress() {
    has_my_host_address = 0;
}

void TTNetwork::Update() {
    if (state != 0) {
        frame_count++;
        UtilFrameStart();
        session_manager->Update();
        ftp.Update();
        nos.Update();
        theNuNetEmu.Update();
        UpdateClientStats();
    }
}

void TTNetwork::ProcessEvenWhenPaused(ThingProcessData *data) {
    if (state != 0) {
        Update();
        if (display_page != 0) {
            if (data->pads[0] != NULL && (data->pads[0]->digital_buttons_pressed & PAD_BUTTON_L1)) {
                display_page++;
            }
            if (data->pads[1] != NULL && (data->pads[1]->digital_buttons_pressed & PAD_BUTTON_L1)) {
                display_page++;
            }
            if (data->pads[0] != NULL && (data->pads[0]->digital_buttons_pressed & PAD_BUTTON_R1)) {
                display_page--;
            }
            if (data->pads[1] != NULL && (data->pads[1]->digital_buttons_pressed & PAD_BUTTON_R1)) {
                display_page--;
            }
            if (display_page < 1) {
                display_page = 1;
            }
        }
    }
}

NetLogFile::NetLogFile() {
    state = 0;
    name[0] = 0;
}

i32 NetLogFile::Flush() {
    if (state != 2) {
        return (i32)0xa1000003;
    }
    if (count > 0) {
        NUFILE file = NuFileOpen(name, mode);
        if (file == 0) {
            return (i32)0xa1000001;
        }
        NuFileSeek(file, 0, 2);
        NuFileWrite(file, buffer, count);
        NuFileClose(file);
        count = 0;
        mode = 2;
    }
    return 0;
}

void NETMESSAGE::MakeUnique() {
    MessagePool::CSlot *entry = sm_poolMessageData.Allocate();
    if (data != NULL && entry != NULL) {
        PCByteCopy(entry->GetItem()->GetBytes() + read_offset, data->GetItem()->GetBytes() + read_offset, GetSize());
    } else {
        NetMessagePoolError();
    }
    if (data != NULL) {
        data->DropReference();
    }
    data = entry;
}

void TTNetwork::Send(NETMESSAGE message, u8 channel, V2Peer *peer) {
    if (message.GetSize() > 0) {
        message.UnreadU8Copy(channel);
        RecordSent(message, channel);
        peer->Send(message);
    }
}

void TTNetwork::SendEx(NETMESSAGE message, u8 channel, V2Peer *peer, i32 arg0, i32 arg1) {
    if (message.GetSize() > 0) {
        message.UnreadU8Copy(channel);
        RecordSent(message, channel);
        peer->SendEx(message, arg0, arg1);
    }
}

void TTNetwork::Broadcast(NETMESSAGE message, u8 channel) {
    if (message.GetSize() > 0) {
        message.UnreadU8Copy(channel);
        RecordSent(message, channel);
        for (V2Peer *peer = V2SessionManager::GetInstance()->GetFirstPeer(); peer != NULL; peer = peer->Next()) {
            message.MakeUnique();
            peer->Send(message);
        }
    }
}

void TTNetwork::BroadcastEx(NETMESSAGE message, u8 channel) {
    if (message.GetSize() > 0) {
        message.UnreadU8Copy(channel);
        RecordSent(message, channel);
        for (V2Peer *peer = V2SessionManager::GetInstance()->GetFirstPeer(); peer != NULL; peer = peer->Next()) {
            message.MakeUnique();
            peer->SendEx(message, 0, 0);
        }
    }
}

TTNetwork theTTNetwork;
