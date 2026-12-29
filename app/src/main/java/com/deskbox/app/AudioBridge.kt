package com.deskbox.app

import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioTrack
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import java.io.InputStream
import java.net.InetSocketAddress
import java.net.Socket

/**
 * Real low-latency audio bridge: reads 44.1 kHz 16-bit stereo PCM from PulseAudio's
 * module-simple-protocol-tcp (127.0.0.1:4712) inside Kali NetHunter PRoot and plays it live
 * through Android AudioTrack (speakers / Bluetooth / wired headset).
 */
class AudioBridge(private val onLog: (String) -> Unit) {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private var workerJob: Job? = null
    @Volatile private var activeSocket: Socket? = null
    @Volatile private var activeTrack: AudioTrack? = null

    fun start(host: String = "127.0.0.1", port: Int = 4712) {
        stop()
        workerJob = scope.launch {
            val sampleRate = 44100
            val channelConfig = AudioFormat.CHANNEL_OUT_STEREO
            val encoding = AudioFormat.ENCODING_PCM_16BIT
            val minBuf = AudioTrack.getMinBufferSize(sampleRate, channelConfig, encoding)
                .coerceAtLeast(8192)
            val bufBytes = minBuf * 2

            while (isActive) {
                var socket: Socket? = null
                var track: AudioTrack? = null
                try {
                    socket = Socket()
                    socket.tcpNoDelay = true
                    socket.connect(InetSocketAddress(host, port), 1000)
                    socket.soTimeout = 5000
                    activeSocket = socket

                    track = AudioTrack.Builder()
                        .setAudioAttributes(
                            AudioAttributes.Builder()
                                .setUsage(AudioAttributes.USAGE_MEDIA)
                                .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
                                .build()
                        )
                        .setAudioFormat(
                            AudioFormat.Builder()
                                .setSampleRate(sampleRate)
                                .setEncoding(encoding)
                                .setChannelMask(channelConfig)
                                .build()
                        )
                        .setBufferSizeInBytes(bufBytes)
                        .setTransferMode(AudioTrack.MODE_STREAM)
                        .build()
                    activeTrack = track
                    track.play()
                    onLog("[Audio] Live sound connected (44.1kHz Stereo)")

                    val input: InputStream = socket.getInputStream()
                    val pcm = ByteArray(4096)
                    while (isActive) {
                        val n = try {
                            input.read(pcm)
                        } catch (_: java.net.SocketTimeoutException) {
                            // Silence idle window — keep stream alive
                            continue
                        }
                        if (n < 0) break
                        if (n > 0) {
                            track.write(pcm, 0, n)
                        }
                    }
                } catch (_: Exception) {
                    // PulseAudio not listening yet — retry gently
                } finally {
                    runCatching { track?.stop() }
                    runCatching { track?.release() }
                    activeTrack = null
                    runCatching { socket?.close() }
                    activeSocket = null
                }
                if (isActive) delay(1200L)
            }
        }
    }

    fun stop() {
        workerJob?.cancel()
        workerJob = null
        runCatching { activeSocket?.close() }
        activeSocket = null
        runCatching { activeTrack?.stop() }
        runCatching { activeTrack?.release() }
        activeTrack = null
    }
}
