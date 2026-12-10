#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <winsock2.h>
#  define KCBS_CLOSE(fd) ::closesocket(SOCKET(fd))
#  define KCBS_RECV(fd, buf, len) ::recv(SOCKET(fd), reinterpret_cast<char*>(buf), int(len), 0)
#  define KCBS_SEND(fd, buf, len) ::send(SOCKET(fd), reinterpret_cast<const char*>(buf), int(len), 0)
#  define KCBS_SHUTDOWN(fd) ::shutdown(SOCKET(fd), SD_BOTH)
#  ifndef MSG_NOSIGNAL
#    define MSG_NOSIGNAL 0
#  endif
#else
#  include <arpa/inet.h>
#  include <netdb.h>
#  include <sys/socket.h>
#  include <sys/time.h>
#  include <unistd.h>
#  define KCBS_CLOSE(fd) ::close(fd)
#  define KCBS_RECV(fd, buf, len) ::recv(fd, buf, len, 0)
#  define KCBS_SEND(fd, buf, len) ::send(fd, buf, len, MSG_NOSIGNAL)
#  define KCBS_SHUTDOWN(fd) ::shutdown(fd, SHUT_RDWR)
#endif

#include "net_iq_source.h"


#ifndef KCBS2_NO_TLS
#  include <openssl/rand.h>
#  include <openssl/ssl.h>
#else
   struct ssl_st; struct ssl_ctx_st;
   typedef struct ssl_st SSL; typedef struct ssl_ctx_st SSL_CTX;
#  define SSL_shutdown(x) 0
#  define SSL_free(x) do {} while (0)
#  define SSL_CTX_free(x) do {} while (0)
#  define SSL_read(x, b, n) -1
#  define SSL_write(x, b, n) -1
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <sstream>
#include <vector>

#ifdef KCBS2_NO_TLS
#  define TLS_client_method() nullptr
#  define SSL_new(ctx) nullptr
#  define SSL_CTX_new(m) ((SSL_CTX*)nullptr)
#  define SSL_connect(s) 0
#  define RAND_bytes(b, n) 0
   static inline int randFallback(unsigned char* p, int n) {
       static uint64_t s0 = 0x9E3779B97F4A7C15ull;
       for (int i = 0; i < n; ++i) { s0 ^= s0 << 13; s0 ^= s0 >> 7; s0 ^= s0 << 17; p[i] = (unsigned char)(s0 >> 24); }
       return 1;
   }
#endif

namespace player {

// A recv() that timed out (SO_RCVTIMEO) or was interrupted should be retried.
// Winsock reports that through WSAGetLastError(), not errno, so checking errno
// alone on Windows turns every 1-second lull into a dropped connection.
static bool recvShouldRetry() {
#ifdef _WIN32
    const int e = WSAGetLastError();
    return e == WSAETIMEDOUT || e == WSAEWOULDBLOCK || e == WSAEINTR;
#else
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
#endif
}

// On Windows the socket timeouts are DWORD milliseconds; on POSIX they are struct timeval.
static void setSocketTimeout(int fd, int sec) {
#ifdef _WIN32
    DWORD ms = DWORD(sec * 1000);
    setsockopt(SOCKET(fd), SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&ms), sizeof(ms));
    setsockopt(SOCKET(fd), SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&ms), sizeof(ms));
#else
    timeval tv{sec, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif
}

#ifdef _WIN32
struct WinsockInit { WinsockInit(); };
WinsockInit::WinsockInit() { WSADATA w{}; WSAStartup(MAKEWORD(2, 2), &w); }
static WinsockInit g_winsockInit;
#endif

struct NetIqSource::SocketConn {
    int fd = -1;
    SSL_CTX* sslCtx = nullptr;
    SSL* ssl = nullptr;
    bool tls = false;

    void closeConn() {
        if (ssl) {
            SSL_shutdown(ssl);
            SSL_free(ssl);
            ssl = nullptr;
        }
        if (sslCtx) {
            SSL_CTX_free(sslCtx);
            sslCtx = nullptr;
        }
        if (fd >= 0) {
            KCBS_SHUTDOWN(fd);
            KCBS_CLOSE(fd);
            fd = -1;
        }
    }

    int readBytes(void* buf, size_t len) {
        if (tls && ssl) return SSL_read(ssl, buf, int(len));
        if (fd >= 0) return int(KCBS_RECV(fd, buf, len));
        return -1;
    }

    bool readExact(void* dst, size_t len, const std::atomic<bool>& stopFlag) {
        auto* p = static_cast<uint8_t*>(dst);
        size_t got = 0;
        while (got < len && !stopFlag.load(std::memory_order_relaxed)) {
            const int r = readBytes(p + got, len - got);
            if (r > 0) {
                got += size_t(r);
            } else if (r == 0) {
                return false;
            } else {
                if (recvShouldRetry()) continue;
                return false;
            }
        }
        return got == len;
    }

    bool writeAll(const void* src, size_t len) {
        const auto* p = static_cast<const uint8_t*>(src);
        size_t sent = 0;
        while (sent < len) {
            const int w = (tls && ssl) ? SSL_write(ssl, p + sent, int(len - sent))
                                       : int(KCBS_SEND(fd, p + sent, len - sent));
            if (w <= 0) return false;
            sent += size_t(w);
        }
        return true;
    }
};

namespace {

std::string base64Encode(const uint8_t* data, size_t len) {
    static constexpr char kTbl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    for (size_t i = 0; i < len; i += 3) {
        const uint32_t b0 = data[i];
        const uint32_t b1 = (i + 1 < len) ? data[i + 1] : 0;
        const uint32_t b2 = (i + 2 < len) ? data[i + 2] : 0;
        const uint32_t v = (b0 << 16) | (b1 << 8) | b2;
        out.push_back(kTbl[(v >> 18) & 63]);
        out.push_back(kTbl[(v >> 12) & 63]);
        out.push_back((i + 1 < len) ? kTbl[(v >> 6) & 63] : '=');
        out.push_back((i + 2 < len) ? kTbl[v & 63] : '=');
    }
    return out;
}

#ifdef _WIN32
int connectTcp(const std::string& host, int port, int timeoutSec = 5) {
    hostent* he = gethostbyname(host.c_str());
    if (!he || he->h_addrtype != AF_INET || he->h_length != 4) return -1;
    sockaddr_in sa{};
    sa.sin_family = AF_INET;
    sa.sin_port = htons((unsigned short)port);
    std::memcpy(&sa.sin_addr, he->h_addr_list[0], 4);
    const SOCKET s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return -1;
    setSocketTimeout((int)s, timeoutSec);
    if (::connect(s, reinterpret_cast<sockaddr*>(&sa), sizeof(sa)) != 0) {
        closesocket(s);
        return -1;
    }
    setSocketTimeout((int)s, 1);
    return (int)s;
}
#else
int connectTcp(const std::string& host, int port, int timeoutSec = 5) {
    struct addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo* res = nullptr;
    const std::string portStr = std::to_string(port);
    if (getaddrinfo(host.c_str(), portStr.c_str(), &hints, &res) != 0 || !res) {
        return -1;
    }

    int fd = -1;
    for (auto* p = res; p; p = p->ai_next) {
        fd = ::socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (fd < 0) continue;
        setSocketTimeout(fd, timeoutSec);
        if (::connect(fd, p->ai_addr, p->ai_addrlen) == 0) {
            setSocketTimeout(fd, 1);
            break;
        }
        KCBS_CLOSE(fd);
        fd = -1;
    }
    freeaddrinfo(res);
    return fd;
}
#endif

} // namespace

NetIqSource::NetIqSource(NetIqConfig cfg) : cfg_(std::move(cfg)) {
    centerHz_.store(cfg_.centerHz, std::memory_order_relaxed);
    rtlGainTenths_.store(cfg_.rtlTcpGainTenths, std::memory_order_relaxed);
    if (cfg_.protocol == NetProtocol::KiwiSdr) sampleRate_.store(12000.0, std::memory_order_relaxed);
    else if (cfg_.protocol == NetProtocol::RtlTcp) sampleRate_.store(cfg_.rtlTcpSampleRate, std::memory_order_relaxed);
    else sampleRate_.store(48000.0, std::memory_order_relaxed);
}

NetIqSource::~NetIqSource() {
    stop();
}

const char* NetIqSource::name() const {
    switch (cfg_.protocol) {
        case NetProtocol::UberSdr: return "Net: UberSDR WS";
        case NetProtocol::KiwiSdr: return "Net: KiwiSDR WS";
        case NetProtocol::RtlTcp: return "Net: rtl_tcp";
    }
    return "Network IQ";
}

void NetIqSource::setStatus(const std::string& s) {
    std::lock_guard<std::mutex> lk(statusMtx_);
    status_ = s;
}

std::string NetIqSource::statusText() const {
    std::lock_guard<std::mutex> lk(statusMtx_);
    return status_;
}

bool NetIqSource::start(IqCallback cb) {
    stop();
    cb_ = std::move(cb);
    stopRequested_.store(false, std::memory_order_relaxed);
    running_.store(true, std::memory_order_relaxed);
    setStatus("Connecting to " + cfg_.host + ":" + std::to_string(cfg_.port) + "...");
    worker_ = std::thread(&NetIqSource::runLoop, this);
    return true;
}

void NetIqSource::stop() {
    stopRequested_.store(true, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lk(txMtx_);
        if (activeConn_ && activeConn_->fd >= 0) {
            KCBS_SHUTDOWN(activeConn_->fd);
        }
    }
    if (worker_.joinable()) {
        worker_.join();
    }
    running_.store(false, std::memory_order_relaxed);
    setStatus("Disconnected");
}

bool NetIqSource::sendRtlTcpCmd(SocketConn& conn, uint8_t cmd, uint32_t param) {
    uint8_t pkt[5];
    pkt[0] = cmd;
    const uint32_t be = htonl(param);
    std::memcpy(pkt + 1, &be, 4);
    std::lock_guard<std::mutex> lk(txMtx_);
    return conn.writeAll(pkt, sizeof(pkt));
}

bool NetIqSource::sendWsText(SocketConn& conn, const std::string& text) {
    std::vector<uint8_t> frame;
    frame.reserve(text.size() + 10);
    frame.push_back(0x81); // FIN + Text opcode
    const size_t n = text.size();
    if (n < 126) {
        frame.push_back(uint8_t(0x80 | n));
    } else if (n < 65536) {
        frame.push_back(0x80 | 126);
        frame.push_back(uint8_t((n >> 8) & 0xFF));
        frame.push_back(uint8_t(n & 0xFF));
    } else {
        return false;
    }
    uint8_t mask[4]{};
#ifdef KCBS2_NO_TLS
    randFallback(mask, 4);
#else
    RAND_bytes(mask, 4);
#endif
    frame.insert(frame.end(), mask, mask + 4);
    for (size_t i = 0; i < n; ++i) {
        frame.push_back(uint8_t(text[i]) ^ mask[i & 3]);
    }
    std::lock_guard<std::mutex> lk(txMtx_);
    return conn.writeAll(frame.data(), frame.size());
}

bool NetIqSource::setFrequency(double hz) {
    centerHz_.store(hz, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lk(txMtx_);
    if (!activeConn_) return true;
    if (cfg_.protocol == NetProtocol::RtlTcp) {
        uint8_t pkt[5]{0x01, 0, 0, 0, 0};
        const uint32_t be = htonl(uint32_t(hz));
        std::memcpy(pkt + 1, &be, 4);
        return activeConn_->writeAll(pkt, sizeof(pkt));
    }
    // KiwiSDR and UberSDR frequency retune
    if (cfg_.protocol == NetProtocol::KiwiSdr) {
        char buf[128];
        std::snprintf(buf, sizeof(buf), "SET mod=iq low_cut=-6000 high_cut=6000 freq=%.3f", hz / 1000.0);
        // Send directly under lock
        std::string msg(buf);
        std::vector<uint8_t> frame{0x81, uint8_t(0x80 | msg.size()), 0x11, 0x22, 0x33, 0x44};
        for (size_t i = 0; i < msg.size(); ++i) frame.push_back(uint8_t(msg[i]) ^ frame[2 + (i & 3)]);
        return activeConn_->writeAll(frame.data(), frame.size());
    }
    if (cfg_.protocol == NetProtocol::UberSdr) {
        char buf[128];
        std::snprintf(buf, sizeof(buf), "{\"type\":\"tune\",\"frequency\":%lld,\"mode\":\"iq48\"}", static_cast<long long>(std::llround(hz)));
        std::string msg(buf);
        std::vector<uint8_t> frame{0x81, uint8_t(0x80 | msg.size()), 0x12, 0x34, 0x56, 0x78};
        for (size_t i = 0; i < msg.size(); ++i) frame.push_back(uint8_t(msg[i]) ^ frame[2 + (i & 3)]);
        return activeConn_->writeAll(frame.data(), frame.size());
    }
    return true;
}

bool NetIqSource::setGain(double gainDb) {
    const int tenths = int(std::llround(gainDb * 10.0));
    rtlGainTenths_.store(tenths, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lk(txMtx_);
    if (activeConn_ && cfg_.protocol == NetProtocol::RtlTcp) {
        uint8_t pkt[5]{0x04, 0, 0, 0, 0};
        const uint32_t be = htonl(uint32_t(tenths));
        std::memcpy(pkt + 1, &be, 4);
        return activeConn_->writeAll(pkt, sizeof(pkt));
    }
    return true;
}

void NetIqSource::runLoop() {
    SocketConn conn;
    conn.fd = connectTcp(cfg_.host, cfg_.port);
    if (conn.fd < 0) {
        setStatus("TCP connect failed: " + cfg_.host + ":" + std::to_string(cfg_.port));
        running_.store(false, std::memory_order_relaxed);
        return;
    }

#ifdef KCBS2_NO_TLS
    if (cfg_.protocol != NetProtocol::RtlTcp && cfg_.useTls) {
        conn.closeConn();
        setStatus("TLS not available in this build (open the receiver on a plain ws port)");
        running_.store(false, std::memory_order_relaxed);
        return;
    }
#else
    if (cfg_.protocol != NetProtocol::RtlTcp && cfg_.useTls) {
        conn.sslCtx = SSL_CTX_new(TLS_client_method());
        if (!conn.sslCtx) {
            conn.closeConn();
            setStatus("OpenSSL context creation failed");
            running_.store(false, std::memory_order_relaxed);
            return;
        }
        conn.ssl = SSL_new(conn.sslCtx);
        SSL_set_tlsext_host_name(conn.ssl, cfg_.host.c_str());
        SSL_set_fd(conn.ssl, conn.fd);
        if (SSL_connect(conn.ssl) != 1) {
            conn.closeConn();
            setStatus("TLS handshake failed for " + cfg_.host);
            running_.store(false, std::memory_order_relaxed);
            return;
        }
        conn.tls = true;
    }
#endif

    {
        std::lock_guard<std::mutex> lk(txMtx_);
        activeConn_ = &conn;
    }

    if (cfg_.protocol == NetProtocol::RtlTcp) {
        runRtlTcp(conn);
    } else {
        runWebSocket(conn);
    }

    {
        std::lock_guard<std::mutex> lk(txMtx_);
        activeConn_ = nullptr;
    }
    conn.closeConn();
    running_.store(false, std::memory_order_relaxed);
    if (!stopRequested_.load(std::memory_order_relaxed) && statusText().find("failed") == std::string::npos &&
        statusText().rfind("KiwiSDR ", 0) != 0) {
        setStatus("Stream closed");
    }
}

void NetIqSource::runRtlTcp(SocketConn& conn) {
    uint8_t hdr[12]{};
    if (!conn.readExact(hdr, sizeof(hdr), stopRequested_) || std::memcmp(hdr, "RTL0", 4) != 0) {
        setStatus("rtl_tcp handshake failed (missing RTL0 header)");
        return;
    }
    const double sr = cfg_.rtlTcpSampleRate;
    sampleRate_.store(sr, std::memory_order_relaxed);
    sendRtlTcpCmd(conn, 0x02, uint32_t(sr));
    sendRtlTcpCmd(conn, 0x09, uint32_t(cfg_.rtlTcpDirectSampling));
    sendRtlTcpCmd(conn, 0x01, uint32_t(centerHz_.load(std::memory_order_relaxed)));
    sendRtlTcpCmd(conn, 0x03, 1); // manual gain
    sendRtlTcpCmd(conn, 0x04, uint32_t(rtlGainTenths_.load(std::memory_order_relaxed)));

    setStatus("Streaming rtl_tcp " + cfg_.host + ":" + std::to_string(cfg_.port));
    std::vector<uint8_t> raw(16384);
    std::vector<std::complex<float>> iq(8192);
    constexpr float inv = 1.0f / 127.5f;

    while (!stopRequested_.load(std::memory_order_relaxed)) {
        const int r = conn.readBytes(raw.data(), raw.size());
        if (r > 0) {
            const size_t n = size_t(r) / 2;
            for (size_t i = 0; i < n; ++i) {
                iq[i] = {(float(raw[2 * i]) - 127.5f) * inv, (float(raw[2 * i + 1]) - 127.5f) * inv};
            }
            if (cb_ && n > 0) cb_(iq.data(), n, sr);
        } else if (r == 0) {
            break;
        } else if (!recvShouldRetry()) {
            break;
        }
    }
}

void NetIqSource::runWebSocket(SocketConn& conn) {
    uint8_t nonce[16]{};
#ifdef KCBS2_NO_TLS
    randFallback(nonce, sizeof(nonce));
#else
    RAND_bytes(nonce, sizeof(nonce));
#endif
    const std::string wsKey = base64Encode(nonce, sizeof(nonce));

    std::string reqPath = cfg_.path.empty() ? "/" : cfg_.path;
    if (reqPath[0] != '/') reqPath = "/" + reqPath;
    // KiwiSDR only answers "/<timestamp>/SND"; a bare "/SND" (the preset's
    // path) gets no reply at all, so add the timestamp in that case too.
    if (cfg_.protocol == NetProtocol::KiwiSdr &&
        (reqPath.find("/SND") == std::string::npos || reqPath == "/SND")) {
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count();
        reqPath = "/" + std::to_string(ms) + "/SND";
    } else if (cfg_.protocol == NetProtocol::UberSdr && reqPath.find('?') == std::string::npos) {
        reqPath += "?frequency=" + std::to_string(static_cast<long long>(std::llround(centerHz_.load(std::memory_order_relaxed)))) + "&mode=iq48";
    }

    std::ostringstream oss;
    oss << "GET " << reqPath << " HTTP/1.1\r\n"
        << "Host: " << cfg_.host << ":" << cfg_.port << "\r\n"
        << "Upgrade: websocket\r\n"
        << "Connection: Upgrade\r\n"
        << "Sec-WebSocket-Key: " << wsKey << "\r\n"
        << "Sec-WebSocket-Version: 13\r\n\r\n";
    const std::string req = oss.str();
    if (!conn.writeAll(req.data(), req.size())) {
        setStatus("WebSocket upgrade write failed");
        return;
    }

    // Read HTTP response headers up to \r\n\r\n
    std::string hdrBuf;
    char ch = 0;
    while (hdrBuf.size() < 8192 && !stopRequested_.load(std::memory_order_relaxed)) {
        const int r = conn.readBytes(&ch, 1);
        if (r <= 0) {
            if (r < 0 && recvShouldRetry()) continue;
            setStatus("WebSocket upgrade read failed");
            return;
        }
        hdrBuf.push_back(ch);
        if (hdrBuf.size() >= 4 && hdrBuf.compare(hdrBuf.size() - 4, 4, "\r\n\r\n") == 0) {
            break;
        }
    }
    if (hdrBuf.find("101") == std::string::npos) {
        setStatus("WebSocket rejected by server (" + cfg_.host + ")");
        return;
    }

    if (cfg_.protocol == NetProtocol::KiwiSdr) {
        // Follow kiwirecorder's ordering: authenticate first, then send the
        // receiver setup only after the server announces sample_rate, and
        // acknowledge the audio rate only after it announces audio_rate.
        // Commands sent before those announcements are not acted on, and the
        // server then never starts the SND stream.
        sendWsText(conn, "SET auth t=kiwi p=");
        sampleRate_.store(12000.0, std::memory_order_relaxed);
    } else {
        sampleRate_.store(48000.0, std::memory_order_relaxed);
    }

    setStatus(std::string("Streaming ") + name() + " (" + cfg_.host + ":" + std::to_string(cfg_.port) + ")");

    auto lastKeepalive = std::chrono::steady_clock::now();
    std::vector<uint8_t> msgAccum;
    uint8_t msgOpcode = 0;
    std::vector<std::complex<float>> iqOut;
    bool kiwiConfigured = false;

    while (!stopRequested_.load(std::memory_order_relaxed)) {
        if (cfg_.protocol == NetProtocol::KiwiSdr) {
            const auto now = std::chrono::steady_clock::now();
            if (now - lastKeepalive > std::chrono::seconds(4)) {
                sendWsText(conn, "SET keepalive");
                lastKeepalive = now;
            }
        }

        uint8_t b[2]{};
        if (!conn.readExact(b, 2, stopRequested_)) break;
        const bool fin = (b[0] & 0x80) != 0;
        const uint8_t opcode = b[0] & 0x0F;
        const bool masked = (b[1] & 0x80) != 0;
        uint64_t plen = b[1] & 0x7F;
        if (plen == 126) {
            uint8_t ext[2]{};
            if (!conn.readExact(ext, 2, stopRequested_)) break;
            plen = (uint64_t(ext[0]) << 8) | ext[1];
        } else if (plen == 127) {
            uint8_t ext[8]{};
            if (!conn.readExact(ext, 8, stopRequested_)) break;
            plen = 0;
            for (int i = 0; i < 8; ++i) plen = (plen << 8) | ext[i];
        }
        uint8_t maskKey[4]{};
        if (masked && !conn.readExact(maskKey, 4, stopRequested_)) break;
        if (plen > 8u * 1024u * 1024u) break;

        std::vector<uint8_t> payload(static_cast<size_t>(plen), 0);
        if (plen > 0 && !conn.readExact(payload.data(), size_t(plen), stopRequested_)) break;
        if (masked) {
            for (size_t i = 0; i < payload.size(); ++i) payload[i] ^= maskKey[i & 3];
        }

        if (opcode == 0x08) {
            break; // Close
        } else if (opcode == 0x09) {
            // Reply PONG
            std::vector<uint8_t> pong{0x8A, uint8_t(0x80 | std::min<size_t>(payload.size(), 125)), 0, 0, 0, 0};
            const size_t pn = std::min<size_t>(payload.size(), 125);
            pong.insert(pong.end(), payload.begin(), payload.begin() + std::ptrdiff_t(pn));
            std::lock_guard<std::mutex> lk(txMtx_);
            conn.writeAll(pong.data(), pong.size());
            continue;
        } else if (opcode == 0x0A) {
            continue;
        }

        if (opcode != 0x00) {
            msgOpcode = opcode;
            msgAccum = std::move(payload);
        } else {
            msgAccum.insert(msgAccum.end(), payload.begin(), payload.end());
        }
        if (!fin) continue;

        // KiwiSDR sends its "MSG ..." control lines in binary frames as well as
        // text frames, so recognise them by prefix rather than by opcode.
        const bool kiwiMsg = cfg_.protocol == NetProtocol::KiwiSdr && msgAccum.size() >= 4 &&
                             std::memcmp(msgAccum.data(), "MSG ", 4) == 0;
        if (msgOpcode == 0x01 || kiwiMsg) {
            const std::string txt(msgAccum.begin(), msgAccum.end());
            const auto srPos = txt.find("sample_rate=");
            if (srPos != std::string::npos) {
                const double sr = std::atof(txt.c_str() + srPos + 12);
                if (sr >= 8000.0 && sr <= 48000.0) {
                    sampleRate_.store(sr, std::memory_order_relaxed);
                }
                if (cfg_.protocol == NetProtocol::KiwiSdr && !kiwiConfigured) {
                    kiwiConfigured = true;
                    char tuneBuf[160];
                    std::snprintf(tuneBuf, sizeof(tuneBuf),
                                  "SET mod=iq low_cut=-6000 high_cut=6000 freq=%.3f",
                                  centerHz_.load(std::memory_order_relaxed) / 1000.0);
                    sendWsText(conn, tuneBuf);
                    sendWsText(conn, "SET agc=0 hang=0 thresh=-100 slope=6 decay=1000 manGain=50");
                    sendWsText(conn, "SET squelch=0 max=0");
                    sendWsText(conn, "SET compression=0");
                    sendWsText(conn, "SET ident_user=KCBS-2-Player");
                }
            }
            if (cfg_.protocol == NetProtocol::KiwiSdr) {
                const auto arPos = txt.find("audio_rate=");
                if (arPos != std::string::npos) {
                    const int ar = std::atoi(txt.c_str() + arPos + 11);
                    char arBuf[80];
                    std::snprintf(arBuf, sizeof(arBuf), "SET AR OK in=%d out=48000", ar > 0 ? ar : 12000);
                    sendWsText(conn, arBuf);
                }
                if (txt.find("too_busy=") != std::string::npos) {
                    setStatus("KiwiSDR " + cfg_.host + " is full (all channels busy)");
                } else if (txt.find("badp=1") != std::string::npos) {
                    setStatus("KiwiSDR " + cfg_.host + " rejected the connection (password required)");
                } else if (txt.find("down=") != std::string::npos) {
                    setStatus("KiwiSDR " + cfg_.host + " is down or restarting");
                }
            }
        } else if (msgOpcode == 0x02 && msgAccum.size() >= 4) {
            if (cfg_.protocol == NetProtocol::KiwiSdr) {
                // KiwiSDR SND packet: "SND" + flags(1) + seq(4) + smeter(2) = 10 bytes,
                // and in IQ mode a further 10-byte GPS header follows
                // (last_gps_solution(1) + dummy(1) + gpssec(4) + gpsnsec(4))
                // before the big-endian int16 I/Q samples.
                constexpr size_t kHdr = 10 + 10;
                if (msgAccum.size() > kHdr && std::memcmp(msgAccum.data(), "SND", 3) == 0) {
                    const uint8_t* audio = msgAccum.data() + kHdr;
                    const size_t n = (msgAccum.size() - kHdr) / 4;
                    iqOut.resize(n);
                    constexpr float inv = 1.0f / 32768.0f;
                    for (size_t i = 0; i < n; ++i) {
                        const int16_t iVal = int16_t((uint16_t(audio[4 * i]) << 8) | audio[4 * i + 1]);
                        const int16_t qVal = int16_t((uint16_t(audio[4 * i + 2]) << 8) | audio[4 * i + 3]);
                        iqOut[i] = {float(iVal) * inv, float(qVal) * inv};
                    }
                    if (cb_ && n > 0) cb_(iqOut.data(), n, sampleRate_.load(std::memory_order_relaxed));
                }
            } else {
                // UberSDR iq48 binary frame: raw interleaved little-endian int16 I/Q at 48 kHz
                const size_t n = msgAccum.size() / 4;
                iqOut.resize(n);
                constexpr float inv = 1.0f / 32768.0f;
                for (size_t i = 0; i < n; ++i) {
                    int16_t iVal = 0, qVal = 0;
                    std::memcpy(&iVal, msgAccum.data() + 4 * i, 2);
                    std::memcpy(&qVal, msgAccum.data() + 4 * i + 2, 2);
                    iqOut[i] = {float(iVal) * inv, float(qVal) * inv};
                }
                if (cb_ && n > 0) cb_(iqOut.data(), n, sampleRate_.load(std::memory_order_relaxed));
            }
        }
        msgAccum.clear();
    }
}

} // namespace player
