#include "vnc_client.h"

#include <arpa/inet.h>
#include <cstring>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

namespace deskbox {

static uint16_t ReadBE16(const uint8_t* p) {
    return static_cast<uint16_t>((p[0] << 8) | p[1]);
}

static uint32_t ReadBE32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

static void WriteBE16(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>((v >> 8) & 0xFF);
    p[1] = static_cast<uint8_t>(v & 0xFF);
}

static void WriteBE32(uint8_t* p, uint32_t v) {
    p[0] = static_cast<uint8_t>((v >> 24) & 0xFF);
    p[1] = static_cast<uint8_t>((v >> 16) & 0xFF);
    p[2] = static_cast<uint8_t>((v >> 8) & 0xFF);
    p[3] = static_cast<uint8_t>(v & 0xFF);
}

VncClient::~VncClient() {
    Disconnect();
    ResetGlResources();
}

void VncClient::SetStatus(const std::string& s) {
    std::lock_guard<std::mutex> lock(statusMtx_);
    status_ = s;
}

void VncClient::Connect(const std::string& host, int port) {
    Disconnect();
    stopFlag_.store(false);
    SetStatus("Connecting to desktop...");
    worker_ = std::thread(&VncClient::WorkerLoop, this, host, port);
}

void VncClient::Disconnect() {
    stopFlag_.store(true);
    int fd = sockFd_.exchange(-1);
    if (fd >= 0) {
        shutdown(fd, SHUT_RDWR);
        close(fd);
    }
    if (worker_.joinable()) {
        worker_.join();
    }
    connected_.store(false);
    dirty_.store(false);
    SetStatus("Disconnected");
}

void VncClient::ResetGlResources() {
    if (glTex_ != 0) {
        glDeleteTextures(1, &glTex_);
        glTex_ = 0;
    }
    texW_ = 0;
    texH_ = 0;
    fullUpload_.store(true);
}

bool VncClient::ReadExact(int fd, uint8_t* buf, size_t len) {
    size_t got = 0;
    while (got < len && !stopFlag_.load()) {
        ssize_t n = recv(fd, buf + got, len - got, 0);
        if (n <= 0) return false;
        got += static_cast<size_t>(n);
    }
    return got == len;
}

bool VncClient::WriteAll(int fd, const uint8_t* buf, size_t len) {
    size_t sent = 0;
    while (sent < len && !stopFlag_.load()) {
        ssize_t n = send(fd, buf + sent, len - sent, MSG_NOSIGNAL);
        if (n <= 0) return false;
        sent += static_cast<size_t>(n);
    }
    return sent == len;
}

void VncClient::WorkerLoop(std::string host, int port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        SetStatus("Socket error");
        return;
    }

    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    struct timeval tv{};
    tv.tv_sec = 5;
    tv.tv_usec = 0;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    if (inet_pton(AF_INET, host.c_str(), &addr.sin_addr) <= 0) {
        close(fd);
        SetStatus("Invalid host");
        return;
    }

    if (connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        close(fd);
        SetStatus("Waiting for Xvnc...");
        return;
    }
    sockFd_.store(fd);

    // 1. RFB ProtocolVersion handshake
    uint8_t ver[12];
    if (!ReadExact(fd, ver, 12)) {
        SetStatus("Handshake failed");
        connected_.store(false);
        return;
    }
    const uint8_t clientVer[12] = {'R','F','B',' ','0','0','3','.','0','0','8','\n'};
    if (!WriteAll(fd, clientVer, 12)) return;

    // 2. Security negotiation (expect SecurityType None = 1)
    uint8_t numSec = 0;
    if (!ReadExact(fd, &numSec, 1) || numSec == 0) {
        SetStatus("Security rejected");
        return;
    }
    std::vector<uint8_t> secTypes(numSec);
    if (!ReadExact(fd, secTypes.data(), numSec)) return;
    bool hasNone = false;
    for (uint8_t t : secTypes) {
        if (t == 1) { hasNone = true; break; }
    }
    if (!hasNone) {
        SetStatus("Unsupported VNC auth");
        return;
    }
    uint8_t pickNone = 1;
    if (!WriteAll(fd, &pickNone, 1)) return;

    uint8_t secResult[4];
    if (!ReadExact(fd, secResult, 4) || ReadBE32(secResult) != 0) {
        SetStatus("Auth failed");
        return;
    }

    // 3. ClientInit (shared=1)
    uint8_t shared = 1;
    if (!WriteAll(fd, &shared, 1)) return;

    // 4. ServerInit
    uint8_t initBuf[24];
    if (!ReadExact(fd, initBuf, 24)) return;
    uint16_t w = ReadBE16(initBuf);
    uint16_t h = ReadBE16(initBuf + 2);
    uint32_t nameLen = ReadBE32(initBuf + 20);
    if (nameLen > 0 && nameLen < 4096) {
        std::vector<uint8_t> nameBuf(nameLen);
        if (!ReadExact(fd, nameBuf.data(), nameLen)) return;
    }
    if (w == 0 || h == 0 || w > 3840 || h > 2160) {
        SetStatus("Invalid desktop size");
        return;
    }

    // 5. SetPixelFormat -> native 32bpp RGBA for zero-copy GL_RGBA texture upload
    uint8_t spf[20] = {};
    spf[0] = 0;  // SetPixelFormat
    spf[4] = 32; // bpp
    spf[5] = 24; // depth
    spf[6] = 0;  // little-endian
    spf[7] = 1;  // true-color
    WriteBE16(spf + 8, 255);  // red-max
    WriteBE16(spf + 10, 255); // green-max
    WriteBE16(spf + 12, 255); // blue-max
    spf[14] = 0;  // red-shift
    spf[15] = 8;  // green-shift
    spf[16] = 16; // blue-shift
    if (!WriteAll(fd, spf, sizeof(spf))) return;

    // 6. SetEncodings -> Raw (0)
    uint8_t enc[8] = {};
    enc[0] = 2; // SetEncodings
    WriteBE16(enc + 2, 1);
    WriteBE32(enc + 4, 0); // Raw
    if (!WriteAll(fd, enc, sizeof(enc))) return;

    {
        std::lock_guard<std::mutex> lock(fbMtx_);
        framebuffer_.assign(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u, 255u);
        fbWidth_.store(w);
        fbHeight_.store(h);
        fullUpload_.store(true);
        dirty_.store(true);
    }
    connected_.store(true);
    SetStatus("Live Desktop Connected");

    // 7. Initial full framebuffer request
    auto sendFbReq = [&](uint8_t incremental) -> bool {
        uint8_t req[10] = {};
        req[0] = 3; // FramebufferUpdateRequest
        req[1] = incremental;
        WriteBE16(req + 2, 0);
        WriteBE16(req + 4, 0);
        WriteBE16(req + 6, w);
        WriteBE16(req + 8, h);
        std::lock_guard<std::mutex> slock(sendMtx_);
        return WriteAll(fd, req, sizeof(req));
    };

    if (!sendFbReq(0)) {
        connected_.store(false);
        return;
    }

    // 8. Continuous update loop
    std::vector<uint8_t> scratch;
    while (!stopFlag_.load()) {
        uint8_t msgType = 0;
        if (!ReadExact(fd, &msgType, 1)) {
            if (stopFlag_.load()) break;
            // Re-request on brief idle timeout
            continue;
        }
        if (msgType == 0) { // FramebufferUpdate
            uint8_t hdr[3];
            if (!ReadExact(fd, hdr, 3)) break;
            uint16_t numRects = ReadBE16(hdr + 1);
            for (uint16_t r = 0; r < numRects && !stopFlag_.load(); ++r) {
                uint8_t rh[12];
                if (!ReadExact(fd, rh, 12)) {
                    stopFlag_.store(true);
                    break;
                }
                uint16_t rx = ReadBE16(rh);
                uint16_t ry = ReadBE16(rh + 2);
                uint16_t rw = ReadBE16(rh + 4);
                uint16_t rht = ReadBE16(rh + 6);
                int32_t encType = static_cast<int32_t>(ReadBE32(rh + 8));
                if (encType == 0) { // Raw
                    size_t rowBytes = static_cast<size_t>(rw) * 4u;
                    size_t rectBytes = rowBytes * static_cast<size_t>(rht);
                    if (rectBytes > 64u * 1024u * 1024u) {
                        stopFlag_.store(true);
                        break;
                    }
                    scratch.resize(rectBytes);
                    if (!ReadExact(fd, scratch.data(), rectBytes)) {
                        stopFlag_.store(true);
                        break;
                    }
                    std::lock_guard<std::mutex> lock(fbMtx_);
                    for (uint16_t row = 0; row < rht; ++row) {
                        int dy = static_cast<int>(ry) + row;
                        if (dy >= h || rx >= w) continue;
                        size_t copyW = (rx + rw <= w) ? rw : (w - rx);
                        uint8_t* dst = framebuffer_.data() + (static_cast<size_t>(dy) * w + rx) * 4u;
                        const uint8_t* src = scratch.data() + static_cast<size_t>(row) * rowBytes;
                        std::memcpy(dst, src, copyW * 4u);
                        // Force opaque alpha for clean GL_RGBA rendering
                        for (size_t px = 3; px < copyW * 4u; px += 4) dst[px] = 255u;
                    }
                    dirty_.store(true);
                } else {
                    break;
                }
            }
            if (!sendFbReq(1)) break;
        } else if (msgType == 1) { // SetColourMapEntries (skip)
            uint8_t hdr[5];
            if (!ReadExact(fd, hdr, 5)) break;
            uint16_t cnt = ReadBE16(hdr + 3);
            std::vector<uint8_t> skip(static_cast<size_t>(cnt) * 6u);
            if (!skip.empty() && !ReadExact(fd, skip.data(), skip.size())) break;
        } else if (msgType == 3) { // ServerCutText (skip)
            uint8_t hdr[7];
            if (!ReadExact(fd, hdr, 7)) break;
            uint32_t len = ReadBE32(hdr + 3);
            if (len < 1024 * 1024) {
                std::vector<uint8_t> skip(len);
                if (len > 0 && !ReadExact(fd, skip.data(), len)) break;
            }
        }
    }

    connected_.store(false);
    int curFd = sockFd_.exchange(-1);
    if (curFd >= 0) close(curFd);
    SetStatus("Disconnected");
}

GLuint VncClient::UpdateAndGetTexture() {
    if (!connected_.load() && glTex_ == 0) return 0;
    int w = fbWidth_.load();
    int h = fbHeight_.load();
    if (w <= 0 || h <= 0) return 0;

    if (glTex_ == 0 || texW_ != w || texH_ != h) {
        if (glTex_ != 0) glDeleteTextures(1, &glTex_);
        glGenTextures(1, &glTex_);
        glBindTexture(GL_TEXTURE_2D, glTex_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        texW_ = w;
        texH_ = h;
        fullUpload_.store(true);
    }

    if (dirty_.exchange(false)) {
        std::lock_guard<std::mutex> lock(fbMtx_);
        if (framebuffer_.size() >= static_cast<size_t>(w) * static_cast<size_t>(h) * 4u) {
            glBindTexture(GL_TEXTURE_2D, glTex_);
            if (fullUpload_.exchange(false)) {
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, framebuffer_.data());
            } else {
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, framebuffer_.data());
            }
        }
    }
    return glTex_;
}

void VncClient::SendPointer(int x, int y, uint8_t buttonMask) {
    int fd = sockFd_.load();
    if (fd < 0 || !connected_.load()) return;
    int w = fbWidth_.load();
    int h = fbHeight_.load();
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (w > 0 && x >= w) x = w - 1;
    if (h > 0 && y >= h) y = h - 1;

    uint8_t msg[6];
    msg[0] = 5; // PointerEvent
    msg[1] = buttonMask;
    WriteBE16(msg + 2, static_cast<uint16_t>(x));
    WriteBE16(msg + 4, static_cast<uint16_t>(y));
    std::lock_guard<std::mutex> slock(sendMtx_);
    WriteAll(fd, msg, sizeof(msg));
}

void VncClient::SendKey(uint32_t keysym, bool down) {
    int fd = sockFd_.load();
    if (fd < 0 || !connected_.load()) return;
    uint8_t msg[8] = {};
    msg[0] = 4; // KeyEvent
    msg[1] = down ? 1 : 0;
    WriteBE32(msg + 4, keysym);
    std::lock_guard<std::mutex> slock(sendMtx_);
    WriteAll(fd, msg, sizeof(msg));
}

void VncClient::SendTextUtf8(const char* utf8) {
    if (!utf8 || !connected_.load()) return;
    for (const char* p = utf8; *p; ++p) {
        unsigned char c = static_cast<unsigned char>(*p);
        if (c >= 0x20 && c <= 0x7E) {
            SendKey(static_cast<uint32_t>(c), true);
            SendKey(static_cast<uint32_t>(c), false);
        }
    }
}

} // namespace deskbox
