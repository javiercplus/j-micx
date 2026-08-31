import java.io.*;
import java.net.*;
import java.nio.ByteBuffer;
import java.security.*;
import javax.net.ssl.*;
import com.sun.net.httpserver.*;
import org.java_websocket.server.DefaultSSLWebSocketServerFactory;
import org.java_websocket.server.WebSocketServer;
import org.java_websocket.WebSocket;
import org.java_websocket.handshake.ClientHandshake;

public class HostServer {

    private static final int HTTP_PORT = 8443;
    private static final int WS_PORT = 8444;

    // Simple HTML page for mobile audio streaming
    private static final String HTML_PAGE = "<!DOCTYPE html>\n" +
        "<html>\n" +
        "<head>\n" +
        "    <title>j-micx</title>\n" +
        "    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n" +
        "    <style>\n" +
        "        body { font-family: sans-serif; text-align: center; padding: 50px; background: #121212; color: #eee; }\n" +
        "        button { padding: 20px 40px; font-size: 22px; cursor: pointer; background: #28a745; color: white; border: none; border-radius: 15px; }\n" +
        "        .stop { background: #dc3545; }\n" +
        "        .status { margin-top: 20px; font-size: 14px; color: #aaa; }\n" +
        "    </style>\n" +
        "</head>\n" +
        "<body>\n" +
        "    <h1>j-micx Audio Stream</h1>\n" +
        "    <button id=\"btn\" onclick=\"toggleMic()\">Start</button>\n" +
        "    <div id=\"status\" class=\"status\">Ready</div>\n" +
        "\n" +
        "    <script>\n" +
        "        let socket;\n" +
        "        let audioContext;\n" +
        "        let mediaStream;\n" +
        "        let processor;\n" +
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
        "            if (wakeLock) { wakeLock.release(); wakeLock = null; }\n" +
        "        }\n" +
        "\n" +
        "        async function toggleMic() {\n" +
        "            if (!isRecording) { await startStreaming(); }\n" +
        "            else { stopStreaming(); }\n" +
        "        }\n" +
        "\n" +
        "        async function startStreaming() {\n" +
        "            try {\n" +
        "                statusLog(\"Loading...\");\n" +
        "                await requestWakeLock();\n" +
        "                mediaStream = await navigator.mediaDevices.getUserMedia({\n" +
        "                    audio: { echoCancellation: false, noiseSuppression: false, autoGainControl: false, latency: 0 }\n" +
        "                });\n" +
        "                statusLog(\"Connecting...\");\n" +
        "                const wsUrl = 'wss://' + window.location.hostname + ':" + WS_PORT + "/ws';\n" +
        "                socket = new WebSocket(wsUrl);\n" +
        "                socket.binaryType = 'arraybuffer';\n" +
        "\n" +
        "                socket.onopen = async () => {\n" +
        "                    statusLog(\"Streaming...\");\n" +
        "                    document.getElementById('btn').innerText = \"Stop\";\n" +
        "                    document.getElementById('btn').classList.add('stop');\n" +
        "                    isRecording = true;\n" +
        "                    audioContext = new (window.AudioContext || window.webkitAudioContext)({ sampleRate: 44100 });\n" +
        "                    const source = audioContext.createMediaStreamSource(mediaStream);\n" +
        "                    processor = audioContext.createScriptProcessor(2048, 1, 1);\n" +
        "                    source.connect(processor);\n" +
        "                    processor.connect(audioContext.destination);\n" +
        "                    processor.onaudioprocess = (e) => {\n" +
        "                        if (socket.readyState === WebSocket.OPEN) {\n" +
        "                            const inputData = e.inputBuffer.getChannelData(0);\n" +
        "                            const l = inputData.length;\n" +
        "                            const buffer = new Int16Array(l);\n" +
        "                            for (let i = 0; i < l; i++) {\n" +
        "                                let s = Math.max(-1, Math.min(1, inputData[i]));\n" +
        "                                buffer[i] = s < 0 ? s * 0x8000 : s * 0x7FFF;\n" +
        "                            }\n" +
        "                            socket.send(buffer.buffer);\n" +
        "                        }\n" +
        "                    };\n" +
        "                };\n" +
        "                socket.onclose = () => { statusLog(\"Connection closed\"); stopStreaming(); };\n" +
        "                socket.onerror = (e) => { \n" +
        "                    statusLog(\"Connection error\"); \n" +
        "                    document.getElementById('status').innerHTML = 'Stream error. <a href=\"https://' + window.location.hostname + ':" + WS_PORT + "/\" target=\"_blank\">Click here to authorize the Secure Audio Port</a>, then return and click Start again.';\n" +
        "                    stopStreaming(); \n" +
        "                };\n" +
        "            } catch (err) {\n" +
        "                alert('Error: ' + err.message);\n" +
        "                releaseWakeLock();\n" +
        "            }\n" +
        "        }\n" +
        "\n" +
        "        function stopStreaming() {\n" +
        "            if (processor) processor.disconnect();\n" +
        "            if (audioContext) audioContext.close();\n" +
        "            if (mediaStream) mediaStream.getTracks().forEach(track => track.stop());\n" +
        "            if (socket) socket.close();\n" +
        "            releaseWakeLock();\n" +
        "            isRecording = false;\n" +
        "            document.getElementById('btn').innerText = \"Start\";\n" +
        "            document.getElementById('btn').classList.remove('stop');\n" +
        "            statusLog(\"Stopped\");\n" +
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

        SSLContext sslContext = SSLContext.getInstance("TLSv1.3");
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
        String serverURL = "https://" + getLocalIP() + ":" + HTTP_PORT + "/";

        // 1. Setup pure HTTPS Server for serving HTML
        HttpsServer httpsServer = HttpsServer.create(new InetSocketAddress(HTTP_PORT), 0);
        httpsServer.setHttpsConfigurator(new HttpsConfigurator(sslContext));

        // Serve main HTML page
        httpsServer.createContext("/", exchange -> {
            byte[] response = HTML_PAGE.getBytes("UTF-8");
            exchange.getResponseHeaders().set("Content-Type", "text/html");
            exchange.sendResponseHeaders(200, response.length);
            try (OutputStream os = exchange.getResponseBody()) {
                os.write(response);
            }
        });

        httpsServer.setExecutor(null);
        httpsServer.start();

        // 2. Setup Secure WebSocket Server for Binary Audio
        WebSocketServer wsServer = new WebSocketServer(new InetSocketAddress(WS_PORT)) {
            private Process paplayProcess = null;
            private OutputStream paplayInput = null;

            @Override
            public void onOpen(WebSocket conn, ClientHandshake handshake) {
                System.out.println("Client connected (WebSocket).");
                try {
                    String[] cmd = {
                        "ffmpeg",
                        "-hide_banner",
                        "-loglevel", "error",    // Avoid flooding the console with ffmpeg logs
                        "-f", "s16le",           // Input format: PCM 16-bit little-endian (sent by the JS client)
                        "-ar", "44100",          // Input sample rate (44.1 kHz, matching the JS client)
                        "-ac", "1",              // Mono (1 channel)
                        "-i", "-",               // Read from stdin (standard input)
                        "-f", "pulse",           // Force output to PulseAudio/PipeWire
                        "-d", MicDevices.MIC_SINK, // Target the null sink explicitly (not the default sink)
                        "j-micx-phone-mic"        // Stream label (cosmetic name in pavucontrol)
                    };
                    paplayProcess = new ProcessBuilder(cmd).start();
                    paplayInput = paplayProcess.getOutputStream();
                } catch (IOException e) {
                    System.err.println("Failed to start ffmpeg: " + e.getMessage());
                }
            }

            @Override
            public void onClose(WebSocket conn, int code, String reason, boolean remote) {
                System.out.println("Client disconnected.");
                if (paplayProcess != null) {
                    paplayProcess.destroy();
                }
                if (paplayInput != null) {
                    try { paplayInput.close(); } catch (Exception ignored) {}
                }
            }

            @Override
            public void onMessage(WebSocket conn, String message) {
                // Not used
            }

            @Override
            public void onMessage(WebSocket conn, ByteBuffer message) {
                if (paplayInput != null) {
                    try {
                        byte[] bytes = new byte[message.remaining()];
                        message.get(bytes);
                        paplayInput.write(bytes);
                        paplayInput.flush();
                    } catch (IOException e) {
                        System.err.println("Error writing to ffmpeg: " + e.getMessage());
                    }
                }
            }

            @Override
            public void onError(WebSocket conn, Exception ex) {
                System.err.println("WebSocket Error: " + ex.getMessage());
            }

            @Override
            public void onStart() {
                // Done
            }
        };

        wsServer.setWebSocketFactory(new DefaultSSLWebSocketServerFactory(sslContext));
        wsServer.start();

        // Output Status
        String ip = getLocalIP();
        System.out.println("\n==================================================");
        System.out.println("  SERVER READY");
        System.out.println("  Open on your phone: https://" + ip + ":" + HTTP_PORT);
        System.out.println("==================================================\n");
    }
}
