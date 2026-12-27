#include "nu2api/numath/nuinline.h"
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
#include "nu2api/nu3d/nuocclusion.h"
#include "nu2api/nucore/NuNetEmu.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/nucore/nuvuvec.h"
#include "nu2api/nufile/nufile.h"

SAGA_DEFINE_VUVEC_CONSTANTS()

/* Network transport: the per-channel listener entries, their statistics and the TTNetwork listener callbacks. */

NetSmallStats::NetSmallStats(const char *stats_name) : name(stats_name) {
}

void NetSmallStats::Update() {
}

NetStats::NetStats(const char *stats_name) : NetSmallStats(stats_name), history_index(0), last_time(0) {
}

void *NetTransportEntry::operator new(u32 size) {
    return theMemoryManager.AllocPool(size, 1);
}

void NetTransportEntry::operator delete(void *memory) {
    theMemoryManager.FreePool(memory, sizeof(NetTransportEntry));
}

NetTransportEntry &NetTransportEntry::operator=(const NetTransportEntry &other) {
    client = other.client;
    channel = other.channel;
    return *this;
}

i32 NetTransportEntry::operator==(const NetTransportEntry &other) {
    if (client == other.client && channel == other.channel) {
        return 1;
    }
    return 0;
}

NetTransportEntry::NetTransportEntry(NetListenerInterface *entry_client, u8 entry_channel, const char *entry_name)
    : client(entry_client), channel(entry_channel), stats(name) {
    if (entry_name != NULL) {
        NuStrNCpy(name, entry_name, 0x20);
    } else {
        name[0] = 0;
    }
}

NetTransportEntry *NetTransportList::Find(const NetTransportEntry &key) {
    for (NetTransportEntry *entry = First(); entry != NULL; entry = entry->Next()) {
        if (*entry == key) {
            return entry;
        }
    }
    return NULL;
}

void NetTransporter::AddListener(NetListenerInterface *client, u8 channel, const char *name) {
    NetTransportEntry *entry = new NetTransportEntry(client, channel, name);
    if (clients.Find(*entry) != NULL) {
        NuError(__FUNCTION__);
        delete entry;
        return;
    }
    clients.InsertAfter(entry, NULL);
}

void NetTransporter::RemoveListener(NetListenerInterface *client, u8 channel) {
    NetTransportEntry key(client, channel, NULL);
    NetTransportEntry *entry = clients.Find(key);
    if (entry != NULL) {
        clients.Remove(entry);
        delete entry;
    }
}

i32 TTNetwork::PeerRequest(const V2Peer &peer) {
    i32 result = 1;
    for (NetTransportEntry *entry = clients.First(); entry != NULL; entry = entry->Next()) {
        if (!entry->client->PeerRequest(peer)) {
            result = 0;
        }
    }
    return result;
}

void TTNetwork::PeerJoined(const V2Peer &peer) {
    for (NetTransportEntry *entry = clients.First(); entry != NULL; entry = entry->Next()) {
        entry->client->PeerJoined(peer);
    }
}

void TTNetwork::PeerLeft(const V2Peer &peer, i32 reason) {
    for (NetTransportEntry *entry = clients.First(); entry != NULL; entry = entry->Next()) {
        entry->client->PeerLeft(peer, reason);
    }
}

void TTNetwork::PeerDead(const V2Peer &peer) {
    for (NetTransportEntry *entry = clients.First(); entry != NULL; entry = entry->Next()) {
        entry->client->PeerDead(peer);
    }
}

void TTNetwork::FtpUpload(FtpFile *file) {
    for (NetTransportEntry *entry = clients.First(); entry != NULL; entry = entry->Next()) {
        entry->client->FtpUpload(file);
    }
}

void TTNetwork::FtpDownload(FtpFile *file) {
    for (NetTransportEntry *entry = clients.First(); entry != NULL; entry = entry->Next()) {
        entry->client->FtpDownload(file);
    }
}

void TTNetwork::FtpComplete(FtpFile *file, i32 result) {
    for (NetTransportEntry *entry = clients.First(); entry != NULL; entry = entry->Next()) {
        entry->client->FtpComplete(file, result);
    }
}

i32 TTNetwork::NosAcquire(NetworkObject *object, const V2Peer &peer) {
    i32 result = 1;
    for (NetTransportEntry *entry = clients.First(); entry != NULL; entry = entry->Next()) {
        if (!entry->client->NosAcquire(object, peer)) {
            result = 0;
        }
    }
    return result;
}

void TTNetwork::NosAdopted(NetworkObject *object, const V2Peer &peer) {
    for (NetTransportEntry *entry = clients.First(); entry != NULL; entry = entry->Next()) {
        entry->client->NosAdopted(object, peer);
    }
}

// noinline: the original calls UpdateClientStats out of line from TTNetwork::Update; VC8 would inline it there.
__declspec(noinline) void TTNetwork::UpdateClientStats() {
    for (NetTransportEntry *entry = clients.First(); entry != NULL; entry = entry->Next()) {
        entry->stats.Update();
    }
}

void TTNetwork::DeliverMessage(NETMESSAGE &message, u8 channel, const V2Peer &peer) {
    for (NetTransportEntry *entry = clients.First(); entry != NULL; entry = entry->Next()) {
        if (entry->channel == channel) {
            entry->stats.totals.values[1] += message.GetSize();
            entry->stats.totals.values[3] += 1;
            entry->client->Receive(message, channel, peer);
        }
    }
}

void TTNetwork::RecordSent(NETMESSAGE message, u8 channel) {
    for (NetTransportEntry *entry = clients.First(); entry != NULL; entry = entry->Next()) {
        if (entry->channel == channel) {
            entry->stats.totals.values[0] += message.GetSize();
            entry->stats.totals.values[2] += 1;
            break;
        }
    }
}

void TTNetwork::RecordReceived(NETMESSAGE message, u8 channel) {
    for (NetTransportEntry *entry = clients.First(); entry != NULL; entry = entry->Next()) {
        if (entry->channel == channel) {
            entry->stats.totals.values[1] += message.GetSize();
            entry->stats.totals.values[3] += 1;
            break;
        }
    }
}
