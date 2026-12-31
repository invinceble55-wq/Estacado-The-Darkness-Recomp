// Shared offline adapter state and guest ABI. No host network calls.
namespace {
constexpr uint32_t kSocketError = 0xFFFFFFFFu;
constexpr uint32_t kWsaEFault = 10014;
constexpr uint32_t kWsaEInval = 10022;
constexpr uint32_t kWsaEWouldBlock = 10035;
constexpr uint32_t kWsaENotSock = 10038;
constexpr uint32_t kWsaEProtoNoSupport = 10043;
constexpr uint32_t kWsaEOpNotSupp = 10045;
constexpr uint32_t kWsaEAfNoSupport = 10047;
constexpr uint32_t kWsaENetDown = 10050;
constexpr uint32_t kWsaENotConn = 10057;
constexpr uint32_t kWsaVerNotSupported = 10092;
constexpr uint32_t kIoctlNonBlocking = 0x8004667Eu;  // FIONBIO
constexpr uint32_t kIoctlBytesReadable = 0x4004667Fu;  // FIONREAD
// XNET_GET_XNADDR_ETHERNET: the adapter has its link-layer address, no IP.
constexpr uint32_t kXnAddrEthernet = 0x00000002u;
// Locally administered unicast address for the offline adapter (never sent).
constexpr uint8_t kOfflineAdapterAddress[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
thread_local uint32_t networkLastError = 0;

uint32_t NetworkFailure(uint32_t error) {
    networkLastError = error;
    return kSocketError;
}

struct OfflineSocket {
    uint32_t type{};  // 1 stream, 2 datagram
    uint16_t port{};
    bool nonBlocking{};
    bool listening{};
    bool connected{};  // datagram default peer only; streams never connect
};

// Sockets of the offline adapter: local state only, no host sockets.
class OfflineSockets {
public:
    uint32_t Open(uint32_t type) {
        std::lock_guard<std::mutex> lock(mutex_);
        const uint32_t handle = nextHandle_;
        nextHandle_ += 4;
        sockets_[handle] = OfflineSocket{type};
        return handle;
    }
    bool Close(uint32_t handle) {
        std::lock_guard<std::mutex> lock(mutex_);
        return sockets_.erase(handle) != 0;
    }
    bool Get(uint32_t handle, OfflineSocket* socket) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = sockets_.find(handle);
        if (it == sockets_.end()) return false;
        if (socket) *socket = it->second;
        return true;
    }
    template <typename Change> bool Update(uint32_t handle, Change update) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = sockets_.find(handle);
        if (it == sockets_.end()) return false;
        update(it->second);
        return true;
    }
    uint16_t EphemeralPort() {
        std::lock_guard<std::mutex> lock(mutex_);
        const uint16_t port = nextPort_;
        nextPort_ = nextPort_ == 65535 ? 49152 : uint16_t(nextPort_ + 1);
        return port;
    }

private:
    std::mutex mutex_;
    std::unordered_map<uint32_t, OfflineSocket> sockets_;
    uint32_t nextHandle_ = 0x5C0C0004u;
    uint16_t nextPort_ = 49152;
};

OfflineSockets& GetOfflineSockets() {
    static OfflineSockets sockets;
    return sockets;
}

// Nothing ever arrives on the offline adapter: a blocking receive, accept or
// select without a timeout waits like a console with no traffic, until the
// runtime stops.
[[noreturn]] void WaitForeverOffline() {
    for (;;) {
        if (GuestRuntimeStopRequested()) throw GuestRuntimeStop{};
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}

void WaitOffline(std::chrono::microseconds duration) {
    const auto end = std::chrono::steady_clock::now() + duration;
    for (;;) {
        if (GuestRuntimeStopRequested()) throw GuestRuntimeStop{};
        const auto now = std::chrono::steady_clock::now();
        if (now >= end) return;
        std::this_thread::sleep_for(std::min<std::chrono::steady_clock::duration>(
            end - now, std::chrono::milliseconds(50)));
    }
}

// One line per entry point and value (a status or a message id): enough
// evidence without flooding the log.
void LogOfflineCall(const char* name, uint32_t value) {
    static std::mutex mutex;
    static std::unordered_set<std::string> logged;
    std::string key = std::string(name) + ':' + std::to_string(value);
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (!logged.insert(key).second) return;
    }
    std::cout << "IMPORT_CALL name=__imp__" << name << " offline=1 value=0x" << std::hex
              << value << std::dec << '\n';
}

}  // namespace

// --- Winsock (every NetDll entry takes the XNet caller id in r3) ----------

PPC_FUNC(__imp__NetDll_WSAStartup) {
    RuntimeTraceImport("NetDll_WSAStartup", ctx);
    const uint16_t requested = static_cast<uint16_t>(ctx.r4.u32);
    const uint32_t data = ctx.r5.u32;
    const uint8_t major = requested & 0xFF;
    const uint8_t minor = requested >> 8;
    if (major < 1) {
        ctx.r3.u64 = kWsaVerNotSupported;
        return;
    }
    // WSADATA: wVersion, wHighVersion, szDescription[257], szSystemStatus[129],
    // iMaxSockets, iMaxUdpDg (Winsock 2: unused), lpVendorInfo (left as is).
    const uint16_t version = (major > 2 || (major == 2 && minor > 2)) ? uint16_t(0x0202) : requested;
    if (data && ValidGuestRange(data, 0x18C)) {
        PPC_STORE_U16(data + 0, version);
        PPC_STORE_U16(data + 2, 0x0202);
        PPC_STORE_U8(data + 4, 0);
        PPC_STORE_U8(data + 4 + 257, 0);
        PPC_STORE_U16(data + 0x186, 0);
        PPC_STORE_U16(data + 0x188, 0);
    }
    ctx.r3.u64 = 0;
    std::cout << "IMPORT_CALL name=__imp__NetDll_WSAStartup requested=0x" << std::hex
              << requested << " version=0x" << version << std::dec
              << " adapter=offline status=0x0\n";
}

PPC_FUNC(__imp__NetDll_WSACleanup) {
    RuntimeTraceImport("NetDll_WSACleanup", ctx);
    ctx.r3.u64 = 0;
}

PPC_FUNC(__imp__NetDll_WSAGetLastError) {
    RuntimeTraceImport("NetDll_WSAGetLastError", ctx);
    ctx.r3.u64 = networkLastError;
}

PPC_FUNC(__imp__NetDll_socket) {
    RuntimeTraceImport("NetDll_socket", ctx);
    const uint32_t family = ctx.r4.u32;
    const uint32_t type = ctx.r5.u32;
    const uint32_t protocol = ctx.r6.u32;
    constexpr uint32_t kInet = 2, kStream = 1, kDatagram = 2;
    constexpr uint32_t kTcp = 6, kUdp = 17, kVdp = 254;
    uint32_t result;
    if (family != kInet) {
        result = NetworkFailure(kWsaEAfNoSupport);
    } else if (type == kStream && (protocol == 0 || protocol == kTcp)) {
        result = GetOfflineSockets().Open(type);
    } else if (type == kDatagram && (protocol == 0 || protocol == kUdp || protocol == kVdp)) {
        result = GetOfflineSockets().Open(type);
    } else {
        result = NetworkFailure(kWsaEProtoNoSupport);
    }
    ctx.r3.u64 = result;
    std::cout << "IMPORT_CALL name=__imp__NetDll_socket family=" << family << " type=" << type
              << " protocol=" << protocol << " socket=0x" << std::hex << result << std::dec
              << '\n';
}

PPC_FUNC(__imp__NetDll_closesocket) {
    RuntimeTraceImport("NetDll_closesocket", ctx);
    ctx.r3.u64 = GetOfflineSockets().Close(ctx.r4.u32) ? 0u : NetworkFailure(kWsaENotSock);
}

PPC_FUNC(__imp__NetDll_bind) {
    RuntimeTraceImport("NetDll_bind", ctx);
    const uint32_t handle = ctx.r4.u32;
    const uint32_t address = ctx.r5.u32;
    const uint32_t length = ctx.r6.u32;
    if (!GetOfflineSockets().Get(handle, nullptr)) {
        ctx.r3.u64 = NetworkFailure(kWsaENotSock);
        return;
    }
    if (!ValidGuestRange(address, 16) || length < 16) {
        ctx.r3.u64 = NetworkFailure(kWsaEFault);
        return;
    }
    if (PPC_LOAD_U16(address + 0) != 2) {
        ctx.r3.u64 = NetworkFailure(kWsaEAfNoSupport);
        return;
    }
    uint16_t port = PPC_LOAD_U16(address + 2);
    if (!port) port = GetOfflineSockets().EphemeralPort();
    GetOfflineSockets().Update(handle, [port](OfflineSocket& socket) { socket.port = port; });
    ctx.r3.u64 = 0;
    std::cout << "IMPORT_CALL name=__imp__NetDll_bind socket=0x" << std::hex << handle
              << std::dec << " port=" << port << " status=0x0\n";
}

PPC_FUNC(__imp__NetDll_ioctlsocket) {
    RuntimeTraceImport("NetDll_ioctlsocket", ctx);
    const uint32_t handle = ctx.r4.u32;
    const uint32_t command = ctx.r5.u32;
    const uint32_t argument = ctx.r6.u32;
    if (!GetOfflineSockets().Get(handle, nullptr)) {
        ctx.r3.u64 = NetworkFailure(kWsaENotSock);
        return;
    }
    if (!ValidGuestRange(argument, 4)) {
        ctx.r3.u64 = NetworkFailure(kWsaEFault);
        return;
    }
    if (command == kIoctlNonBlocking) {
        const bool nonBlocking = PPC_LOAD_U32(argument) != 0;
        GetOfflineSockets().Update(handle, [nonBlocking](OfflineSocket& socket) {
            socket.nonBlocking = nonBlocking;
        });
        ctx.r3.u64 = 0;
    } else if (command == kIoctlBytesReadable) {
        PPC_STORE_U32(argument, 0);
        ctx.r3.u64 = 0;
    } else {
        ctx.r3.u64 = NetworkFailure(kWsaEInval);
    }
}

PPC_FUNC(__imp__NetDll_setsockopt) {
    RuntimeTraceImport("NetDll_setsockopt", ctx);
    ctx.r3.u64 = GetOfflineSockets().Get(ctx.r4.u32, nullptr) ? 0u : NetworkFailure(kWsaENotSock);
}

PPC_FUNC(__imp__NetDll_getpeername) {
    RuntimeTraceImport("NetDll_getpeername", ctx);
    OfflineSocket socket;
    ctx.r3.u64 = GetOfflineSockets().Get(ctx.r4.u32, &socket) ? NetworkFailure(kWsaENotConn)
                                                            : NetworkFailure(kWsaENotSock);
}

// No link: a stream connection fails; a datagram socket only records its
// default peer, as it does on any adapter.
PPC_FUNC(__imp__NetDll_connect) {
    RuntimeTraceImport("NetDll_connect", ctx);
    const uint32_t handle = ctx.r4.u32;
    OfflineSocket socket;
    if (!GetOfflineSockets().Get(handle, &socket)) {
        ctx.r3.u64 = NetworkFailure(kWsaENotSock);
    } else if (socket.type == 2) {
        GetOfflineSockets().Update(handle, [](OfflineSocket& s) { s.connected = true; });
        ctx.r3.u64 = 0;
    } else {
        ctx.r3.u64 = NetworkFailure(kWsaENetDown);
    }
    LogOfflineCall("NetDll_connect", ctx.r3.u32);
}

PPC_FUNC(__imp__NetDll_listen) {
    RuntimeTraceImport("NetDll_listen", ctx);
    const uint32_t handle = ctx.r4.u32;
    OfflineSocket socket;
    if (!GetOfflineSockets().Get(handle, &socket)) {
        ctx.r3.u64 = NetworkFailure(kWsaENotSock);
    } else if (socket.type != 1) {
        ctx.r3.u64 = NetworkFailure(kWsaEOpNotSupp);
    } else {
        GetOfflineSockets().Update(handle, [](OfflineSocket& s) { s.listening = true; });
        ctx.r3.u64 = 0;
    }
}

PPC_FUNC(__imp__NetDll_accept) {
    RuntimeTraceImport("NetDll_accept", ctx);
    OfflineSocket socket;
    if (!GetOfflineSockets().Get(ctx.r4.u32, &socket)) {
        ctx.r3.u64 = NetworkFailure(kWsaENotSock);
    } else if (!socket.listening) {
        ctx.r3.u64 = NetworkFailure(kWsaEInval);
    } else if (socket.nonBlocking) {
        ctx.r3.u64 = NetworkFailure(kWsaEWouldBlock);
    } else {
        WaitForeverOffline();
    }
}

PPC_FUNC(__imp__NetDll_recv) {
    RuntimeTraceImport("NetDll_recv", ctx);
    OfflineSocket socket;
    if (!GetOfflineSockets().Get(ctx.r4.u32, &socket)) {
        ctx.r3.u64 = NetworkFailure(kWsaENotSock);
    } else if (socket.type == 1 || !socket.connected) {
        ctx.r3.u64 = NetworkFailure(kWsaENotConn);
    } else if (socket.nonBlocking) {
        ctx.r3.u64 = NetworkFailure(kWsaEWouldBlock);
    } else {
        WaitForeverOffline();
    }
}

PPC_FUNC(__imp__NetDll_recvfrom) {
    RuntimeTraceImport("NetDll_recvfrom", ctx);
    OfflineSocket socket;
    if (!GetOfflineSockets().Get(ctx.r4.u32, &socket)) {
        ctx.r3.u64 = NetworkFailure(kWsaENotSock);
    } else if (socket.type == 1) {
        ctx.r3.u64 = NetworkFailure(kWsaENotConn);
    } else if (!socket.port) {
        ctx.r3.u64 = NetworkFailure(kWsaEInval);
    } else if (socket.nonBlocking) {
        ctx.r3.u64 = NetworkFailure(kWsaEWouldBlock);
    } else {
        WaitForeverOffline();
    }
}

PPC_FUNC(__imp__NetDll_send) {
    RuntimeTraceImport("NetDll_send", ctx);
    OfflineSocket socket;
    const uint32_t length = ctx.r6.u32;
    if (!GetOfflineSockets().Get(ctx.r4.u32, &socket)) {
        ctx.r3.u64 = NetworkFailure(kWsaENotSock);
    } else if (socket.type == 1 || !socket.connected) {
        ctx.r3.u64 = NetworkFailure(kWsaENotConn);
    } else {
        ctx.r3.u64 = length;  // the datagram leaves no cable
    }
}

// A datagram (System Link discovery, game traffic) is accepted and goes
// nowhere: with no cable nothing is sent and nothing answers.
PPC_FUNC(__imp__NetDll_sendto) {
    RuntimeTraceImport("NetDll_sendto", ctx);
    OfflineSocket socket;
    const uint32_t handle = ctx.r4.u32;
    const uint32_t buffer = ctx.r5.u32;
    const uint32_t length = ctx.r6.u32;
    if (!GetOfflineSockets().Get(handle, &socket)) {
        ctx.r3.u64 = NetworkFailure(kWsaENotSock);
    } else if (socket.type == 1) {
        ctx.r3.u64 = NetworkFailure(kWsaENotConn);
    } else if (length && !ValidGuestRange(buffer, length)) {
        ctx.r3.u64 = NetworkFailure(kWsaEFault);
    } else {
        if (!socket.port) {
            const uint16_t port = GetOfflineSockets().EphemeralPort();
            GetOfflineSockets().Update(handle, [port](OfflineSocket& s) { s.port = port; });
        }
        ctx.r3.u64 = length;
    }
    LogOfflineCall("NetDll_sendto", ctx.r3.u32 == kSocketError ? networkLastError : 0u);
}

// fd_set: count, then up to 64 socket handles. No socket ever becomes
// readable or raises an exception; datagram sockets are writable.
PPC_FUNC(__imp__NetDll_select) {
    RuntimeTraceImport("NetDll_select", ctx);
    const uint32_t sets[3] = {ctx.r5.u32, ctx.r6.u32, ctx.r7.u32};
    const uint32_t timeout = ctx.r8.u32;
    uint32_t ready = 0;
    for (uint32_t kind = 0; kind < 3; ++kind) {
        const uint32_t set = sets[kind];
        if (!set) continue;
        if (!ValidGuestRange(set, 4 + 64 * 4)) {
            ctx.r3.u64 = NetworkFailure(kWsaEFault);
            return;
        }
        const uint32_t count = PPC_LOAD_U32(set);
        if (count > 64) {
            ctx.r3.u64 = NetworkFailure(kWsaEInval);
            return;
        }
        uint32_t kept = 0;
        for (uint32_t index = 0; index < count; ++index) {
            const uint32_t handle = PPC_LOAD_U32(set + 4 + index * 4);
            OfflineSocket socket;
            if (!GetOfflineSockets().Get(handle, &socket)) {
                ctx.r3.u64 = NetworkFailure(kWsaENotSock);
                return;
            }
            if (kind == 1 && socket.type == 2) {
                PPC_STORE_U32(set + 4 + kept * 4, handle);
                ++kept;
            }
        }
        PPC_STORE_U32(set, kept);
        ready += kept;
    }
    if (!ready) {
        if (!timeout) WaitForeverOffline();
        if (!ValidGuestRange(timeout, 8)) {
            ctx.r3.u64 = NetworkFailure(kWsaEFault);
            return;
        }
        const int64_t seconds = static_cast<int32_t>(PPC_LOAD_U32(timeout + 0));
        const int64_t micros = static_cast<int32_t>(PPC_LOAD_U32(timeout + 4));
        const int64_t total = std::max<int64_t>(0, seconds * 1'000'000 + micros);
        WaitOffline(std::chrono::microseconds(std::min<int64_t>(total, 3'600'000'000LL)));
    }
    ctx.r3.u64 = ready;
}

PPC_FUNC(__imp__NetDll___WSAFDIsSet) {
    RuntimeTraceImport("NetDll___WSAFDIsSet", ctx);
    const uint32_t handle = ctx.r3.u32;
    const uint32_t set = ctx.r4.u32;
    uint32_t found = 0;
    if (ValidGuestRange(set, 4 + 64 * 4)) {
        const uint32_t count = std::min<uint32_t>(PPC_LOAD_U32(set), 64);
        for (uint32_t index = 0; index < count && !found; ++index) {
            found = PPC_LOAD_U32(set + 4 + index * 4) == handle ? 1u : 0u;
        }
    }
    ctx.r3.u64 = found;
}

// No network event ever occurs on the offline adapter.
PPC_FUNC(__imp__NetDll_WSAEventSelect) {
    RuntimeTraceImport("NetDll_WSAEventSelect", ctx);
    const uint32_t handle = ctx.r4.u32;
    if (!GetOfflineSockets().Update(handle, [](OfflineSocket& s) { s.nonBlocking = true; })) {
        ctx.r3.u64 = NetworkFailure(kWsaENotSock);
        return;
    }
    ctx.r3.u64 = 0;
}

// --- XNet ------------------------------------------------------------------

PPC_FUNC(__imp__NetDll_XNetStartup) {
    RuntimeTraceImport("NetDll_XNetStartup", ctx);
    ctx.r3.u64 = 0;
    std::cout << "IMPORT_CALL name=__imp__NetDll_XNetStartup adapter=offline status=0x0\n";
}

// XNADDR: ina, inaOnline, wPortOnline, abEnet[6], abOnline[20] (36 bytes).
// No cable: the adapter has its link-layer address and no IP address.
PPC_FUNC(__imp__NetDll_XNetGetTitleXnAddr) {
    RuntimeTraceImport("NetDll_XNetGetTitleXnAddr", ctx);
    const uint32_t address = ctx.r4.u32;
    if (!ValidGuestRange(address, 36)) {
        ctx.r3.u64 = 0x00000001u;  // XNET_GET_XNADDR_NONE
        return;
    }
    for (uint32_t offset = 0; offset < 36; ++offset) PPC_STORE_U8(address + offset, 0);
    for (uint32_t index = 0; index < 6; ++index) {
        PPC_STORE_U8(address + 10 + index, kOfflineAdapterAddress[index]);
    }
    ctx.r3.u64 = kXnAddrEthernet;
    LogOfflineCall("NetDll_XNetGetTitleXnAddr", kXnAddrEthernet);
}

// Machine ids come from the online part of an address; there is none.
PPC_FUNC(__imp__NetDll_XNetXnAddrToMachineId) {
    RuntimeTraceImport("NetDll_XNetXnAddrToMachineId", ctx);
    const uint32_t output = ctx.r5.u32;
    if (ValidGuestRange(output, 8)) PPC_STORE_U64(output, 0);
    ctx.r3.u64 = kWsaEInval;
    LogOfflineCall("NetDll_XNetXnAddrToMachineId", kWsaEInval);
}

PPC_FUNC(__imp__NetDll_XNetXnAddrToInAddr) {
    RuntimeTraceImport("NetDll_XNetXnAddrToInAddr", ctx);
    const uint32_t output = ctx.r6.u32;
    if (ValidGuestRange(output, 4)) PPC_STORE_U32(output, 0);
    ctx.r3.u64 = kWsaENetDown;
    LogOfflineCall("NetDll_XNetXnAddrToInAddr", kWsaENetDown);
}

PPC_FUNC(__imp__NetDll_XNetInAddrToXnAddr) {
    RuntimeTraceImport("NetDll_XNetInAddrToXnAddr", ctx);
    ctx.r3.u64 = kWsaEInval;
    LogOfflineCall("NetDll_XNetInAddrToXnAddr", kWsaEInval);
}

// Session keys are local cryptography: a random key id (system link kind,
// flag bits clear) and key exchange key.
PPC_FUNC(__imp__NetDll_XNetCreateKey) {
    RuntimeTraceImport("NetDll_XNetCreateKey", ctx);
    const uint32_t keyId = ctx.r4.u32;
    const uint32_t key = ctx.r5.u32;
    if (!ValidGuestRange(keyId, 8) || !ValidGuestRange(key, 16)) {
        ctx.r3.u64 = kWsaEFault;
        return;
    }
    uint8_t bytes[24]{};
    FillOfflineSessionBytes(bytes, sizeof(bytes));
    bytes[0] &= 0x0F;
    for (uint32_t index = 0; index < 8; ++index) PPC_STORE_U8(keyId + index, bytes[index]);
    for (uint32_t index = 0; index < 16; ++index) PPC_STORE_U8(key + index, bytes[8 + index]);
    ctx.r3.u64 = 0;
    LogOfflineCall("NetDll_XNetCreateKey", 0);
}

PPC_FUNC(__imp__NetDll_XNetRegisterKey) {
    RuntimeTraceImport("NetDll_XNetRegisterKey", ctx);
    ctx.r3.u64 = 0;
    LogOfflineCall("NetDll_XNetRegisterKey", 0);
}

PPC_FUNC(__imp__NetDll_XNetUnregisterKey) {
    RuntimeTraceImport("NetDll_XNetUnregisterKey", ctx);
    ctx.r3.u64 = 0;
}

// A host's quality-of-service listener: nobody can probe it.
PPC_FUNC(__imp__NetDll_XNetQosListen) {
    RuntimeTraceImport("NetDll_XNetQosListen", ctx);
    ctx.r3.u64 = 0;
    LogOfflineCall("NetDll_XNetQosListen", 0);
}

// Probing other consoles needs the network. r3 caller, r4-r10 the first seven
// arguments; cProbes, dwBitsPerSec, dwFlags, hEvent and the XNQOS** result
// follow on the stack (+0x54 .. +0x74).
PPC_FUNC(__imp__NetDll_XNetQosLookup) {
    RuntimeTraceImport("NetDll_XNetQosLookup", ctx);
    const uint32_t result = ValidGuestRange(ctx.r1.u32, 0x78u) ? PPC_LOAD_U32(ctx.r1.u32 + 0x74u) : 0;
    if (ValidGuestRange(result, 4)) PPC_STORE_U32(result, 0);
    ctx.r3.u64 = kWsaENetDown;
    LogOfflineCall("NetDll_XNetQosLookup", kWsaENetDown);
}

PPC_FUNC(__imp__NetDll_XNetQosRelease) {
    RuntimeTraceImport("NetDll_XNetQosRelease", ctx);
    ctx.r3.u64 = 0;
}

PPC_FUNC(__imp__NetDll_XNetDnsLookup) {
    RuntimeTraceImport("NetDll_XNetDnsLookup", ctx);
    const uint32_t result = ctx.r6.u32;
    if (ValidGuestRange(result, 4)) PPC_STORE_U32(result, 0);
    ctx.r3.u64 = kWsaENetDown;
    LogOfflineCall("NetDll_XNetDnsLookup", kWsaENetDown);
}

PPC_FUNC(__imp__NetDll_XNetDnsRelease) {
    RuntimeTraceImport("NetDll_XNetDnsRelease", ctx);
    ctx.r3.u64 = 0;
}
