#pragma once

#include <GLES3/gl3.h>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace deskbox {

/**
 * Lightweight, zero-dependency RFB 3.8 client streaming the real TigerVNC/Xvnc desktop
 * (127.0.0.1:5901) directly into an OpenGL ES 3.0 texture inside Dear ImGui.
 * Works identically on Snapdragon, MediaTek, Exynos, PowerVR, Mali, and Unisoc GPUs.
 */
class VncClient {
public:
    VncClient() = default;
    ~VncClient();

    void Connect(const std::string& host, int port);
    void Disconnect();

    // Must be called on the GL thread to upload updated pixels & return texture ID (0 if not ready)
    GLuint UpdateAndGetTexture();
    void ResetGlResources();

    void SendPointer(int x, int y, uint8_t buttonMask);
    void SendScroll(int x, int y, bool scrollUp);
    void SendKey(uint32_t keysym, bool down);
    void SendTextUtf8(const char* utf8);

    bool IsConnected() const { return connected_.load(); }
    bool HasFirstFrame() const { return hasFirstFrame_.load(); }
    int FrameWidth() const { return fbWidth_.load(); }
    int FrameHeight() const { return fbHeight_.load(); }
    std::string StatusText() const {
        std::lock_guard<std::mutex> lock(statusMtx_);
        return status_;
    }

private:
    void WorkerLoop(std::string host, int port);
    bool ReadExact(int fd, uint8_t* buf, size_t len);
    bool ReadExactAllowTimeout(int fd, uint8_t* buf, size_t len, bool& timedOut);
    bool WriteAll(int fd, const uint8_t* buf, size_t len);
    void SetStatus(const std::string& s);
    void MarkDirtyRect(int x, int y, int rw, int rh);

    std::atomic<bool> stopFlag_{false};
    std::atomic<bool> connected_{false};
    std::atomic<bool> hasFirstFrame_{false};
    std::atomic<bool> dirty_{false};
    std::atomic<bool> fullUpload_{true};
    std::atomic<int> fbWidth_{0};
    std::atomic<int> fbHeight_{0};
    std::atomic<int> sockFd_{-1};

    std::thread worker_;
    std::mutex fbMtx_;
    std::mutex sendMtx_;
    mutable std::mutex statusMtx_;
    std::string status_ = "Idle";
    std::vector<uint8_t> framebuffer_;
    int dirtyX0_ = 0;
    int dirtyY0_ = 0;
    int dirtyX1_ = 0;
    int dirtyY1_ = 0;

    GLuint glTex_ = 0;
    int texW_ = 0;
    int texH_ = 0;
};

} // namespace deskbox
