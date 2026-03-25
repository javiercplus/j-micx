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

/**
 * HostServerPC - NEW server for PC audio sharing
 * Completely separate from HostServer.java (original mic-only server)
 *
 * This server:
 * - Receives phone mic audio via WebSocket -> plays on PC (paplay)
 * - Captures PC desktop audio via parec -> sends to phone via WebSocket
 * - Serves HTML that can receive and play PC audio
 */
public class HostServerPC {

    private static final int HTTP_PORT = 8443;
    private static final int WS_PORT = 8444;
    private static final String SINK_NAME = System.getProperty("sinkName", "j-micx-sink");

    // HTML page that can receive PC audio
    private static final String HTML_PAGE = "<!DOCTYPE html>\n" +
        "<html>\n" +
        "<head>\n" +
        "    <title>j-micx PC Audio</title>\n" +
        "    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n" +
        "    <style>\n" +
        "        body { font-family: sans-serif; text-align: center; padding: 50px; background: #121212; color: #eee; }\n" +
        "        button { padding: 20px 40px; font-size: 22px; cursor: pointer; background: #28a745; color: white; border: none; border-radius: 15px; }\n" +
        "        .stop { background: #dc3545; }\n" +
        "        .status { margin-top: 20px; font-size: 14px; color: #aaa; }\n" +
        "        .pc-audio-indicator { display: inline-block; margin: 20px; padding: 15px; background: #6f42c1; border-radius: 10px; animation: pulse 1s infinite; }\n" +
        "        @keyframes pulse { 0%, 100% { opacity: 1; } 50% { opacity: 0.6; } }\n" +
        "    </style>\n" +
        "</head>\n" +
        "<body>\n" +
        "    <h1>j-micx PC Audio Stream</h1>\n" +
        "    <div class=\"pc-audio-indicator\">Receiving PC Desktop Audio</div>\n" +
        "    <button id=\"btn\" onclick=\"toggleMic()\">Start Mic</button>\n" +
        "    <div id=\"status\" class=\"status\">Ready</div>\n" +
        "\n" +
        "    <script>\n" +
        "        const WS_PORT = window.location.port || '8444';\n" +
        "        let socket, audioContext, mediaStream, processor;\n" +
        "        let isRecording = false, wakeLock = null;\n" +
        "\n" +
        "        async function requestWakeLock() {\n" +
        "            try { if ('wakeLock' in navigator) { wakeLock = await navigator.wakeLock.request('screen'); } } catch (err) {}\n" +
        "        }\n" +
        "        function releaseWakeLock() { if (wakeLock) { wakeLock.release(); wakeLock = null; } }\n" +
        "\n" +
        "        async function toggleMic() {\n" +
        "            if (!isRecording) { await startStreaming(); } else { stopStreaming(); }\n" +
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
        "                const wsUrl = 'wss://' + window.location.hostname + ':' + WS_PORT + '/ws';\n" +
        "                socket = new WebSocket(wsUrl);\n" +
        "                socket.binaryType = 'arraybuffer';\n" +
        "\n" +
        "                socket.onopen = async () => {\n" +
        "                    statusLog(\"Streaming mic to PC...\");\n" +
        "                    document.getElementById('btn').innerText = \"Stop Mic\";\n" +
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
        "                socket.onerror = (e) => { statusLog(\"Connection error\"); stopStreaming(); };\n" +
        "                socket.onmessage = (e) => {\n" +
        "                    if (e.data instanceof ArrayBuffer) {\n" +
        "                        playPcAudio(e.data);\n" +
        "                    }\n" +
        "                };\n" +
        "            } catch (err) {\n" +
        "                alert('Error: ' + err.message);\n" +
        "                releaseWakeLock();\n" +
        "            }\n" +
        "        }\n" +
        "\n" +
        "        function playPcAudio(data) {\n" +
        "            if (!audioContext) {\n" +
        "                audioContext = new (window.AudioContext || window.webkitAudioContext)({ sampleRate: 44100 });\n" +
        "            }\n" +
        "            const audioBuffer = audioContext.createBuffer(1, data.byteLength / 2, 44100);\n" +
        "            const samples = audioBuffer.getChannelData(0);\n" +
        "            const int16Data = new Int16Array(data);\n" +
        "            for (let i = 0; i < int16Data.length; i++) { samples[i] = int16Data[i] / 32768.0; }\n" +
        "            const source = audioContext.createBufferSource();\n" +
        "            source.buffer = audioBuffer;\n" +
        "            source.connect(audioContext.destination);\n" +
        "            source.start(0);\n" +
        "        }\n" +
        "\n" +
        "        function stopStreaming() {\n" +
        "            if (processor) processor.disconnect();\n" +
        "            if (audioContext) audioContext.close();\n" +
        "            if (mediaStream) mediaStream.getTracks().forEach(track => track.stop());\n" +
        "            if (socket) socket.close();\n" +
        "            releaseWakeLock();\n" +
        "            isRecording = false;\n" +
        "            document.getElementById('btn').innerText = \"Start Mic\";\n" +
        "            document.getElementById('btn').classList.remove('stop');\n" +
        "            statusLog(\"Stopped\");\n" +
        "        }\n" +
        "\n" +
        "        function statusLog(msg) { document.getElementById('status').innerText = msg; }\n" +
        "\n" +
        "        document.addEventListener('visibilitychange', async () => {\n" +
        "            if (wakeLock !== null && document.visibilityState === 'visible') { await requestWakeLock(); }\n" +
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
        SSLContext sslContext = createSSLContext();

        // 1. Setup HTTPS Server for serving HTML
        HttpsServer httpsServer = HttpsServer.create(new InetSocketAddress(HTTP_PORT), 0);
        httpsServer.setHttpsConfigurator(new HttpsConfigurator(sslContext));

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

        // 2. Setup Secure WebSocket Server for Bidirectional Audio
        WebSocketServer wsServer = new WebSocketServer(new InetSocketAddress(WS_PORT)) {
            private Process paplayProcess = null;
            private OutputStream paplayInput = null;
            private Process parecProcess = null;
            private InputStream parecInput = null;
            private Thread pcAudioThread = null;

            @Override
            public void onOpen(WebSocket conn, ClientHandshake handshake) {
                System.out.println("[HostServerPC] Client connected (WebSocket).");

                // Start phone mic -> PC audio
                startPaplay();

                // Start PC desktop audio -> phone
                startPcAudioCapture(conn);
            }

            @Override
            public void onClose(WebSocket conn, int code, String reason, boolean remote) {
                System.out.println("[HostServerPC] Client disconnected.");
                cleanup();
            }

            @Override
            public void onMessage(WebSocket conn, String message) {
                // Text messages not used
            }

            @Override
            public void onMessage(WebSocket conn, ByteBuffer message) {
                // Phone mic audio -> PC (paplay)
                if (paplayInput != null) {
                    try {
                        byte[] bytes = new byte[message.remaining()];
                        message.get(bytes);
                        paplayInput.write(bytes);
                        paplayInput.flush();
                    } catch (IOException e) {
                        System.err.println("[HostServerPC] Error writing to paplay: " + e.getMessage());
                    }
                }
            }

            @Override
            public void onError(WebSocket conn, Exception ex) {
                System.err.println("[HostServerPC] WebSocket Error: " + ex.getMessage());
            }

            @Override
            public void onStart() {
                System.out.println("[HostServerPC] WebSocket server started on port " + WS_PORT);
            }

            private void cleanup() {
                if (paplayProcess != null) {
                    paplayProcess.destroy();
                    paplayProcess = null;
                }
                if (parecProcess != null) {
                    parecProcess.destroy();
                    parecProcess = null;
                }
                if (paplayInput != null) {
                    try { paplayInput.close(); } catch (Exception ignored) {}
                    paplayInput = null;
                }
                if (parecInput != null) {
                    try { parecInput.close(); } catch (Exception ignored) {}
                    parecInput = null;
                }
                if (pcAudioThread != null) {
                    pcAudioThread.interrupt();
                    pcAudioThread = null;
                }
            }

            private void startPaplay() {
                try {
                    String[] cmd = {
                        "paplay",
                        "--device", SINK_NAME,
                        "--raw",
                        "--format=s16le",
                        "--rate=44100",
                        "--channels=1",
                        "--latency=30000"
                    };
                    paplayProcess = new ProcessBuilder(cmd).start();
                    paplayInput = paplayProcess.getOutputStream();
                    System.out.println("[HostServerPC] Started paplay for phone mic audio");
                } catch (IOException e) {
                    System.err.println("[HostServerPC] Failed to start paplay: " + e.getMessage());
                }
            }

            private void startPcAudioCapture(WebSocket conn) {
                try {
                    // Capture from auto_null.monitor (all desktop audio)
                    String[] cmd = {
                        "parec",
                        "--device", "auto_null.monitor",
                        "--raw",
                        "--format=s16le",
                        "--rate=44100",
                        "--channels=2"
                    };
                    parecProcess = new ProcessBuilder(cmd).start();
                    parecInput = parecProcess.getInputStream();

                    System.out.println("[HostServerPC] Started PC audio capture from auto_null.monitor");

                    pcAudioThread = new Thread(() -> {
                        byte[] buffer = new byte[8192];
                        try {
                            while (parecProcess != null && conn.isOpen()) {
                                int bytesRead = parecInput.read(buffer);
                                if (bytesRead > 0) {
                                    ByteBuffer bb = ByteBuffer.wrap(buffer, 0, bytesRead);
                                    conn.send(bb);
                                } else if (bytesRead == -1) {
                                    break;
                                }
                            }
                        } catch (IOException e) {
                            System.err.println("[HostServerPC] PC audio capture error: " + e.getMessage());
                        }
                    });
                    pcAudioThread.start();

                } catch (IOException e) {
                    System.err.println("[HostServerPC] Failed to start PC audio capture: " + e.getMessage());
                }
            }
        };

        wsServer.setWebSocketFactory(new DefaultSSLWebSocketServerFactory(sslContext));
        wsServer.start();

        // Output Status
        String ip = getLocalIP();
        System.out.println("\n==================================================");
        System.out.println("  HOSTSERVERPC READY (PC Audio Sharing Mode)");
        System.out.println("  Open on your phone: https://" + ip + ":" + HTTP_PORT);
        System.out.println("  Phone will receive PC desktop audio automatically");
        System.out.println("  Click 'Start Mic' on phone to send mic to PC");
        System.out.println("==================================================\n");
    }
}
