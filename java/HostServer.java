import java.io.*;
import java.net.*;
import java.security.*;
import javax.net.ssl.*;

public class HostServer {

    private static final int HTTP_PORT = 8443;

    // Simple HTML page for mobile audio streaming (compatible with Firefox & Chromium)
    private static final String HTML_PAGE = "<!DOCTYPE html>\n" +
        "<html>\n" +
        "<head>\n" +
        "    <meta charset=\"UTF-8\">\n" +
        "    <title>j-micx</title>\n" +
        "    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n" +
        "    <style>\n" +
        "        body { font-family: sans-serif; text-align: center; padding: 50px 20px; background: #121212; color: #eee; }\n" +
        "        button { padding: 20px 40px; font-size: 22px; cursor: pointer; background: #28a745; color: white; border: none; border-radius: 15px; }\n" +
        "        .stop { background: #dc3545; }\n" +
        "        .status { margin-top: 20px; font-size: 14px; color: #aaa; word-break: break-word; }\n" +
        "    </style>\n" +
        "</head>\n" +
        "<body>\n" +
        "    <h1>j-micx Audio Stream</h1>\n" +
        "    <button id=\"btn\" onclick=\"toggleMic()\">Start</button>\n" +
        "    <div id=\"status\" class=\"status\">Ready</div>\n" +
        "\n" +
        "    <script>\n" +
        "        let socket = null;\n" +
        "        let audioContext = null;\n" +
        "        let mediaStream = null;\n" +
        "        let processor = null;\n" +
        "        let silentGain = null;\n" +
        "        let isRecording = false;\n" +
        "        let wakeLock = null;\n" +
        "\n" +
        "        async function requestWakeLock() {\n" +
        "            try {\n" +
        "                if ('wakeLock' in navigator) {\n" +
        "                    wakeLock = await navigator.wakeLock.request('screen');\n" +
        "                }\n" +
        "            } catch (err) {}\n" +
        "        }\n" +
        "\n" +
        "        function releaseWakeLock() {\n" +
        "            if (wakeLock) {\n" +
        "                try { wakeLock.release(); } catch (err) {}\n" +
        "                wakeLock = null;\n" +
        "            }\n" +
        "        }\n" +
        "\n" +
        "        async function toggleMic() {\n" +
        "            if (!isRecording) { await startStreaming(); }\n" +
        "            else { stopStreaming(false); }\n" +
        "        }\n" +
        "\n" +
        "        async function startStreaming() {\n" +
        "            try {\n" +
        "                if (!navigator.mediaDevices || !navigator.mediaDevices.getUserMedia) {\n" +
        "                    statusLog('Error: Microphone API requires HTTPS.');\n" +
        "                    return;\n" +
        "                }\n" +
        "                statusLog('Loading...');\n" +
        "\n" +
        "                // Create and resume AudioContext directly inside the user click gesture\n" +
        "                // using the device native sample rate (Firefox throws NotSupportedError\n" +
        "                // if AudioContext sampleRate differs from MediaStream sampleRate).\n" +
        "                const AudioCtx = window.AudioContext || window.webkitAudioContext;\n" +
        "                audioContext = new AudioCtx();\n" +
        "                if (audioContext.state === 'suspended') {\n" +
        "                    await audioContext.resume();\n" +
        "                }\n" +
        "\n" +
        "                await requestWakeLock();\n" +
        "                try {\n" +
        "                    mediaStream = await navigator.mediaDevices.getUserMedia({\n" +
        "                        audio: { echoCancellation: false, noiseSuppression: false, autoGainControl: false }\n" +
        "                    });\n" +
        "                } catch (constraintErr) {\n" +
        "                    mediaStream = await navigator.mediaDevices.getUserMedia({ audio: true });\n" +
        "                }\n" +
        "\n" +
        "                statusLog('Connecting...');\n" +
        "                const sampleRate = Math.round(audioContext.sampleRate || 44100);\n" +
        "                const wsProto = (window.location.protocol === 'https:') ? 'wss://' : 'ws://';\n" +
        "                const wsUrl = wsProto + window.location.host + '/ws?rate=' + sampleRate;\n" +
        "                socket = new WebSocket(wsUrl);\n" +
        "                socket.binaryType = 'arraybuffer';\n" +
        "\n" +
        "                socket.onopen = async () => {\n" +
        "                    try {\n" +
        "                        if (audioContext && audioContext.state === 'suspended') {\n" +
        "                            await audioContext.resume();\n" +
        "                        }\n" +
        "                        const source = audioContext.createMediaStreamSource(mediaStream);\n" +
        "                        processor = audioContext.createScriptProcessor(2048, 1, 1);\n" +
        "                        silentGain = audioContext.createGain();\n" +
        "                        silentGain.gain.value = 0;\n" +
        "                        source.connect(processor);\n" +
        "                        processor.connect(silentGain);\n" +
        "                        silentGain.connect(audioContext.destination);\n" +
        "                        processor.onaudioprocess = (e) => {\n" +
        "                            if (socket && socket.readyState === WebSocket.OPEN) {\n" +
        "                                const inputData = e.inputBuffer.getChannelData(0);\n" +
        "                                const l = inputData.length;\n" +
        "                                const buffer = new Int16Array(l);\n" +
        "                                for (let i = 0; i < l; i++) {\n" +
        "                                    let s = Math.max(-1, Math.min(1, inputData[i]));\n" +
        "                                    buffer[i] = s < 0 ? s * 0x8000 : s * 0x7FFF;\n" +
        "                                }\n" +
        "                                socket.send(buffer.buffer);\n" +
        "                            }\n" +
        "                        };\n" +
        "                        isRecording = true;\n" +
        "                        document.getElementById('btn').innerText = 'Stop';\n" +
        "                        document.getElementById('btn').classList.add('stop');\n" +
        "                        statusLog('Streaming (' + sampleRate + ' Hz)...');\n" +
        "                    } catch (err) {\n" +
        "                        statusLog('Audio error: ' + err.message);\n" +
        "                        stopStreaming(true);\n" +
        "                    }\n" +
        "                };\n" +
        "                socket.onclose = () => {\n" +
        "                    statusLog('Connection closed');\n" +
        "                    stopStreaming(true);\n" +
        "                };\n" +
        "                socket.onerror = () => {\n" +
        "                    statusLog('WebSocket connection error. Reload the page and accept the certificate.');\n" +
        "                    stopStreaming(true);\n" +
        "                };\n" +
        "            } catch (err) {\n" +
        "                statusLog('Error: ' + err.message);\n" +
        "                stopStreaming(true);\n" +
        "            }\n" +
        "        }\n" +
        "\n" +
        "        function stopStreaming(keepStatus) {\n" +
        "            if (processor) {\n" +
        "                try { processor.disconnect(); } catch (e) {}\n" +
        "                processor.onaudioprocess = null;\n" +
        "                processor = null;\n" +
        "            }\n" +
        "            if (silentGain) {\n" +
        "                try { silentGain.disconnect(); } catch (e) {}\n" +
        "                silentGain = null;\n" +
        "            }\n" +
        "            if (audioContext) {\n" +
        "                const ctx = audioContext;\n" +
        "                audioContext = null;\n" +
        "                try { ctx.close(); } catch (e) {}\n" +
        "            }\n" +
        "            if (mediaStream) {\n" +
        "                mediaStream.getTracks().forEach(track => track.stop());\n" +
        "                mediaStream = null;\n" +
        "            }\n" +
        "            if (socket) {\n" +
        "                const s = socket;\n" +
        "                socket = null;\n" +
        "                s.onopen = s.onclose = s.onerror = s.onmessage = null;\n" +
        "                try { s.close(); } catch (e) {}\n" +
        "            }\n" +
        "            releaseWakeLock();\n" +
        "            isRecording = false;\n" +
        "            document.getElementById('btn').innerText = 'Start';\n" +
        "            document.getElementById('btn').classList.remove('stop');\n" +
        "            if (!keepStatus) {\n" +
        "                statusLog('Stopped');\n" +
        "            }\n" +
        "        }\n" +
        "\n" +
        "        function statusLog(msg) { document.getElementById('status').innerText = msg; }\n" +
        "\n" +
        "        document.addEventListener('visibilitychange', async () => {\n" +
        "            if (wakeLock !== null && document.visibilityState === 'visible') {\n" +
        "                await requestWakeLock();\n" +
        "            }\n" +
        "        });\n" +
        "    </script>\n" +
        "</body>\n" +
        "</html>";

    private static SSLContext createSSLContext() throws Exception {
        String keystorePath = System.getProperty("keystore.path", "keystore.jks");
        KeyStore ks = KeyStore.getInstance("JKS");
        try (InputStream ksIs = new FileInputStream(keystorePath)) {
            ks.load(ksIs, "password".toCharArray());
        }
        KeyManagerFactory kmf = KeyManagerFactory.getInstance("SunX509");
        kmf.init(ks, "password".toCharArray());

        TrustManagerFactory tmf = TrustManagerFactory.getInstance("SunX509");
        tmf.init(ks);

        SSLContext sslContext = SSLContext.getInstance("TLS");
        sslContext.init(kmf.getKeyManagers(), tmf.getTrustManagers(), null);
        return sslContext;
    }

    private static String getLocalIP() {
        try (DatagramSocket socket = new DatagramSocket()) {
            socket.connect(InetAddress.getByName("8.8.8.8"), 10002);
            return socket.getLocalAddress().getHostAddress();
        } catch (Exception e) {
            return "127.0.0.1";
        }
    }

    public static void main(String[] args) throws Exception {
        // Make sure the mic feed sink + plug-j-mic source exist before any phone
        // mic stream starts. Otherwise ffmpeg's pulse output would silently fall
        // back to the default sink and the mic audio would play on the speakers.
        MicDevices.ensure();
        Runtime.getRuntime().addShutdownHook(new Thread(MicDevices::cleanup));

        SSLContext sslContext = createSSLContext();

        HttpsWsServer server = new HttpsWsServer(
            HTTP_PORT,
            sslContext,
            path -> HTML_PAGE,
            new HttpsWsServer.WsHandler() {
                private final java.util.concurrent.ConcurrentMap<HttpsWsServer.WsConnection, Process> processes =
                    new java.util.concurrent.ConcurrentHashMap<>();
                private final java.util.concurrent.ConcurrentMap<HttpsWsServer.WsConnection, OutputStream> outputs =
                    new java.util.concurrent.ConcurrentHashMap<>();

                @Override
                public void onOpen(HttpsWsServer.WsConnection conn) {
                    int rate = HttpsWsServer.parseQueryRate(conn.getResource(), 44100);
                    System.out.println("Client connected (WebSocket, " + rate + " Hz).");
                    try {
                        String[] cmd = {
                            "ffmpeg",
                            "-hide_banner",
                            "-loglevel", "error",    // Avoid flooding the console with ffmpeg logs
                            "-f", "s16le",           // Input format: PCM 16-bit little-endian (sent by the JS client)
                            "-ar", String.valueOf(rate), // Match the phone's native sample rate
                            "-ac", "1",              // Mono (1 channel)
                            "-i", "-",               // Read from stdin (standard input)
                            "-f", "pulse",           // Force output to PulseAudio/PipeWire
                            "-d", MicDevices.MIC_SINK, // Target the null sink explicitly (not the default sink)
                            "j-micx-phone-mic"        // Stream label (cosmetic name in pavucontrol)
                        };
                        Process proc = new ProcessBuilder(cmd).start();
                        processes.put(conn, proc);
                        outputs.put(conn, proc.getOutputStream());
                    } catch (IOException e) {
                        System.err.println("Failed to start ffmpeg: " + e.getMessage());
                    }
                }

                @Override
                public void onBinary(HttpsWsServer.WsConnection conn, byte[] data) {
                    OutputStream out = outputs.get(conn);
                    if (out != null) {
                        try {
                            out.write(data);
                            out.flush();
                        } catch (IOException e) {
                            System.err.println("Error writing to ffmpeg: " + e.getMessage());
                        }
                    }
                }

                @Override
                public void onClose(HttpsWsServer.WsConnection conn) {
                    System.out.println("Client disconnected.");
                    OutputStream out = outputs.remove(conn);
                    if (out != null) {
                        try { out.close(); } catch (Exception ignored) {}
                    }
                    Process proc = processes.remove(conn);
                    if (proc != null) {
                        proc.destroy();
                    }
                }

                @Override
                public void onError(HttpsWsServer.WsConnection conn, Exception ex) {
                    System.err.println("WebSocket Error: " + ex.getMessage());
                }
            }
        );

        server.start();

        String ip = getLocalIP();
        System.out.println("\n==================================================");
        System.out.println("  SERVER READY");
        System.out.println("  Open on your phone: https://" + ip + ":" + HTTP_PORT);
        System.out.println("==================================================\n");
    }
}
