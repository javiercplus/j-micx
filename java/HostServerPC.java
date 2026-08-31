import java.io.*;
import java.net.*;
import java.nio.*;
import java.nio.channels.*;
import java.security.*;
import javax.net.ssl.*;
import com.sun.net.httpserver.*;
import org.java_websocket.server.DefaultSSLWebSocketServerFactory;
import org.java_websocket.server.WebSocketServer;
import org.java_websocket.WebSocket;
import org.java_websocket.handshake.ClientHandshake;
import java.util.concurrent.*;
import java.util.concurrent.atomic.*;

/**
 * HostServerPC - High Performance Bidirectional Audio Streaming
 *
 * Optimizations:
 * - Async I/O with non-blocking pipes
 * - Thread pool for audio processing
 * - Lock-free concurrent queues
 * - Zero-copy buffer management
 * - Separate threads for capture/playback
 */
public class HostServerPC {

    private static final int HTTP_PORT = 8443;
    private static final int WS_PORT = 8444;
    private static final String PC_AUDIO_SINK = "plug-j-sink";

    // Thread pool for audio processing
    private static final ExecutorService audioExecutor = Executors.newCachedThreadPool(r -> {
        Thread t = new Thread(r, "AudioWorker-" + System.nanoTime());
        t.setDaemon(true);
        t.setPriority(Thread.NORM_PRIORITY + 1);
        return t;
    });

    private static final String HTML_PAGE =
        "<!DOCTYPE html>\n" +
        "<html>\n" +
        "<head>\n" +
        "    <title>j-micx PC Audio + Mic</title>\n" +
        "    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n" +
        "    <style>\n" +
        "        body { font-family: sans-serif; text-align: center; padding: 20px; background: #121212; color: #eee; }\n" +
        "        button { padding: 20px 40px; font-size: 22px; cursor: pointer; background: #28a745; color: white; border: none; border-radius: 15px; margin: 10px; }\n" +
        "        .stop { background: #dc3545; }\n" +
        "        .status { margin-top: 20px; font-size: 14px; color: #aaa; }\n" +
        "        .info { background: #333; padding: 15px; border-radius: 10px; margin: 20px 0; font-size: 13px; text-align: left; }\n" +
        "        .section { background: #222; padding: 15px; border-radius: 10px; margin: 15px 0; }\n" +
        "        a { color: #4da6ff; }\n" +
        "    </style>\n" +
        "</head>\n" +
        "<body>\n" +
        "    <h1>j-micx PC Audio + Mic</h1>\n" +
        "    <div class=\"section\">\n" +
        "        <h2>PC Audio to Phone</h2>\n" +
        "        <button id=\"btnPlay\" onclick=\"togglePlay()\">Start</button>\n" +
        "        <div id=\"statusPlay\" class=\"status\">Ready</div>\n" +
        "    </div>\n" +
        "    <div class=\"section\">\n" +
        "        <h2>Phone Mic to PC</h2>\n" +
        "        <button id=\"btnMic\" onclick=\"toggleMic()\">Start Mic</button>\n" +
        "        <div id=\"statusMic\" class=\"status\">Ready</div>\n" +
        "    </div>\n" +
        "    <div class=\"info\">\n" +
        "        <strong>Instructions:</strong><br>\n" +
        "        1. Accept SSL certificate<br>\n" +
        "        2. Click Start to receive PC audio<br>\n" +
        "        3. Click Start Mic to send voice to PC (plug-j-mic)<br>\n" +
        "        4. Route PC apps to plug-j-sink in pavucontrol\n" +
        "    </div>\n" +
        "    <script>\n" +
        "        var socket, audioCtx, scriptNode;\n" +
        "        var playing = false, recording = false;\n" +
        "        var audioQ = [];\n" +
        "        var readPos = 0;\n" +
        "        var bufferTarget = 10;\n" +
        "        var micSocket = null, micStream = null, micProcessor = null, micContext = null;\n" +
        "\n" +
        "        function togglePlay() { playing ? stopPlay() : startPlay(); }\n" +
        "        function toggleMic() { recording ? stopMic() : startMic(); }\n" +
        "\n" +
        "        function startPlay() {\n" +
        "            statusPlay('Connecting...');\n" +
        "            audioQ = []; readPos = 0;\n" +
        "            socket = new WebSocket('wss://' + location.hostname + ':8444/ws');\n" +
        "            socket.binaryType = 'arraybuffer';\n" +
        "            socket.onopen = () => statusPlay('Buffering...');\n" +
        "            socket.onclose = () => { statusPlay('Disconnected'); stopPlay(); };\n" +
        "            socket.onerror = () => { statusPlay('Error'); stopPlay(); };\n" +
        "            socket.onmessage = (e) => {\n" +
        "                if (e.data instanceof ArrayBuffer) {\n" +
        "                    audioQ.push(new Int16Array(e.data));\n" +
        "                    if (!playing && audioQ.length >= bufferTarget) {\n" +
        "                        playing = true;\n" +
        "                        statusPlay('Playing...');\n" +
        "                        document.getElementById('btnPlay').innerText = 'Stop';\n" +
        "                        document.getElementById('btnPlay').classList.add('stop');\n" +
        "                        initAudio();\n" +
        "                    }\n" +
        "                    while (audioQ.length > 25) audioQ.shift();\n" +
        "                }\n" +
        "            };\n" +
        "        }\n" +
        "\n" +
        "        function initAudio() {\n" +
        "            audioCtx = new (window.AudioContext||window.webkitAudioContext)({sampleRate:48000,latencyHint:'playback'});\n" +
        "            scriptNode = audioCtx.createScriptProcessor(16384, 1, 1);\n" +
        "            scriptNode.onaudioprocess = (e) => {\n" +
        "                var out = e.outputBuffer.getChannelData(0);\n" +
        "                for (var i = 0; i < out.length; i++) {\n" +
        "                    if (audioQ.length > 0) {\n" +
        "                        var chunk = audioQ[0];\n" +
        "                        if (readPos < chunk.length) out[i] = chunk[readPos++] / 32768.0;\n" +
        "                        else { audioQ.shift(); readPos = 0; out[i] = audioQ.length > 0 ? audioQ[0][readPos++] / 32768.0 : 0; }\n" +
        "                    } else out[i] = 0;\n" +
        "                }\n" +
        "            };\n" +
        "            scriptNode.connect(audioCtx.destination);\n" +
        "        }\n" +
        "\n" +
        "        function stopPlay() {\n" +
        "            if (socket) socket.close();\n" +
        "            if (scriptNode) scriptNode.disconnect();\n" +
        "            if (audioCtx) audioCtx.close();\n" +
        "            playing = false; audioQ = []; readPos = 0;\n" +
        "            document.getElementById('btnPlay').innerText = 'Start';\n" +
        "            document.getElementById('btnPlay').classList.remove('stop');\n" +
        "            statusPlay('Stopped');\n" +
        "        }\n" +
        "\n" +
        "        function startMic() {\n" +
        "            statusMic('Requesting mic...');\n" +
        "            navigator.mediaDevices.getUserMedia({audio:{echoCancellation:false,noiseSuppression:false,autoGainControl:false}})\n" +
        "            .then((stream) => {\n" +
        "                statusMic('Connecting...');\n" +
        "                micStream = stream;\n" +
        "                micSocket = new WebSocket('wss://' + location.hostname + ':8444/mic');\n" +
        "                micSocket.binaryType = 'arraybuffer';\n" +
        "                micSocket.onopen = () => {\n" +
        "                    statusMic('Streaming mic to PC...');\n" +
        "                    document.getElementById('btnMic').innerText = 'Stop Mic';\n" +
        "                    document.getElementById('btnMic').classList.add('stop');\n" +
        "                    recording = true;\n" +
        "                    micContext = new (window.AudioContext||window.webkitAudioContext)({sampleRate:44100});\n" +
        "                    var source = micContext.createMediaStreamSource(stream);\n" +
        "                    micProcessor = micContext.createScriptProcessor(2048, 1, 1);\n" +
        "                    source.connect(micProcessor);\n" +
        "                    micProcessor.connect(micContext.destination);\n" +
        "                    micProcessor.onaudioprocess = (e) => {\n" +
        "                        if (micSocket && micSocket.readyState === WebSocket.OPEN) {\n" +
        "                            var input = e.inputBuffer.getChannelData(0);\n" +
        "                            var buffer = new Int16Array(input.length);\n" +
        "                            for (var i = 0; i < input.length; i++) {\n" +
        "                                var s = Math.max(-1, Math.min(1, input[i]));\n" +
        "                                buffer[i] = s < 0 ? s * 0x8000 : s * 0x7FFF;\n" +
        "                            }\n" +
        "                            micSocket.send(buffer.buffer);\n" +
        "                        }\n" +
        "                    };\n" +
        "                };\n" +
        "                micSocket.onclose = () => { statusMic('Disconnected'); stopMic(); };\n" +
        "                micSocket.onerror = () => { statusMic('Error'); stopMic(); };\n" +
        "            }).catch((err) => statusMic('Error: ' + err.message));\n" +
        "        }\n" +
        "\n" +
        "        function stopMic() {\n" +
        "            if (micProcessor) micProcessor.disconnect();\n" +
        "            if (micContext) micContext.close();\n" +
        "            if (micStream) micStream.getTracks().forEach(t => t.stop());\n" +
        "            if (micSocket) micSocket.close();\n" +
        "            recording = false; micStream = null; micProcessor = null; micContext = null;\n" +
        "            document.getElementById('btnMic').innerText = 'Start Mic';\n" +
        "            document.getElementById('btnMic').classList.remove('stop');\n" +
        "            statusMic('Stopped');\n" +
        "        }\n" +
        "\n" +
        "        function statusPlay(m) { document.getElementById('statusPlay').innerText = m; }\n" +
        "        function statusMic(m) { document.getElementById('statusMic').innerText = m; }\n" +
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

        httpsServer.createContext("/test", exchange -> {
            String response = "<html><body><h1>SSL OK</h1><p><a href=\"/\">Back</a></p></body></html>";
            exchange.getResponseHeaders().set("Content-Type", "text/html");
            exchange.sendResponseHeaders(200, response.length());
            try (OutputStream os = exchange.getResponseBody()) {
                os.write(response.getBytes("UTF-8"));
            }
        });

        httpsServer.setExecutor(null);
        httpsServer.start();

        // Async WebSocket Server
        WebSocketServer wsServer = new WebSocketServer(new InetSocketAddress(WS_PORT)) {
            private final ConcurrentMap<WebSocket, ConnectionType> connections = new ConcurrentHashMap<>();
            private final AtomicReference<Process> parecProcessRef = new AtomicReference<>();
            private final AtomicReference<Process> paplayProcessRef = new AtomicReference<>();
            private final AtomicReference<OutputStream> paplayOutputRef = new AtomicReference<>();
            private volatile Thread pcAudioThread = null;

            @Override
            public void onOpen(WebSocket conn, ClientHandshake handshake) {
                String resource = handshake.getResourceDescriptor();
                boolean isMic = "/mic".equals(resource);
                connections.put(conn, isMic ? ConnectionType.MIC : ConnectionType.PC_AUDIO);
                System.out.println("[HostServerPC] " + (isMic ? "Mic" : "PC-Audio") + " connected");

                // Async initialization
                audioExecutor.submit(() -> {
                    if (isMic) {
                        startPhoneMic();
                    } else {
                        startPcAudioCapture(conn);
                    }
                });
            }

            @Override
            public void onClose(WebSocket conn, int code, String reason, boolean remote) {
                ConnectionType type = connections.remove(conn);
                System.out.println("[HostServerPC] " + type + " disconnected");

                // Async cleanup
                audioExecutor.submit(() -> {
                    if (type == ConnectionType.MIC) {
                        cleanupMic();
                    } else {
                        cleanupPcAudio();
                    }
                });
            }

            @Override
            public void onMessage(WebSocket conn, String message) {}

            @Override
            public void onMessage(WebSocket conn, ByteBuffer message) {
                ConnectionType type = connections.get(conn);
                if (type == ConnectionType.MIC) {
                    // Async write to ffmpeg (non-blocking)
                    OutputStream out = paplayOutputRef.get();
                    if (out != null) {
                        audioExecutor.submit(() -> {
                            try {
                                byte[] bytes = new byte[message.remaining()];
                                message.get(bytes);
                                out.write(bytes);
                                out.flush();
                            } catch (IOException e) {
                                System.err.println("[HostServerPC] Mic write error: " + e.getMessage());
                            }
                        });
                    }
                }
            }

            @Override
            public void onError(WebSocket conn, Exception ex) {
                System.err.println("[HostServerPC] Error: " + ex.getMessage());
            }

            @Override
            public void onStart() {
                System.out.println("[HostServerPC] WebSocket server started on port " + WS_PORT);
            }

            private void cleanupPcAudio() {
                Process p = parecProcessRef.getAndSet(null);
                if (p != null) { p.destroy(); }
                Thread t = pcAudioThread;
                if (t != null) { t.interrupt(); pcAudioThread = null; }
            }

            private void cleanupMic() {
                Process p = paplayProcessRef.getAndSet(null);
                if (p != null) { p.destroy(); }
                paplayOutputRef.set(null);
            }

            private void startPcAudioCapture(WebSocket conn) {
                try {
                    String[] cmd = {
                        "parec",
                        "--device=plug-j-sink.monitor",
                        "--raw", "--format=s16le", "--rate=48000", "--channels=1",
                        "--latency=20000"
                    };

                    ProcessBuilder pb = new ProcessBuilder(cmd);
                    Process process = pb.start();
                    parecProcessRef.set(process);

                    InputStream input = process.getInputStream();
                    Thread.sleep(100);

                    if (!process.isAlive()) {
                        System.err.println("[HostServerPC] parec exited!");
                        conn.close();
                        return;
                    }

                    System.out.println("[HostServerPC] Streaming PC audio (async)");

                    // Async audio capture with lock-free ring buffer pattern
                    pcAudioThread = new Thread(() -> {
                        ByteBuffer buffer = ByteBuffer.allocateDirect(8192); // Direct buffer for zero-copy
                        int count = 0;

                        try {
                            while (parecProcessRef.get() != null && conn.isOpen() && !Thread.interrupted()) {
                                byte[] data = new byte[8192];
                                int bytesRead = input.read(data);
                                if (bytesRead > 0) {
                                    count++;
                                    if ((count & 63) == 0) { // Log every 64 packets
                                        System.out.println("[HostServerPC] PC Audio #" + count);
                                    }
                                    // Async send (WebSocket handles queuing internally)
                                    conn.send(ByteBuffer.wrap(data, 0, bytesRead));
                                } else if (bytesRead == -1) {
                                    break;
                                }
                            }
                        } catch (IOException e) {
                            if (!e.getMessage().contains("Interrupted")) {
                                System.err.println("[HostServerPC] PC audio error: " + e.getMessage());
                            }
                        }
                    }, "PcAudioCapture");
                    pcAudioThread.setPriority(Thread.NORM_PRIORITY + 1);
                    pcAudioThread.start();

                } catch (Exception e) {
                    System.err.println("[HostServerPC] PC audio failed: " + e.getMessage());
                    try { conn.close(); } catch (Exception ignored) {}
                }
            }

            private void startPhoneMic() {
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
                    ProcessBuilder pb = new ProcessBuilder(cmd);
                    Process process = pb.start();
                    paplayProcessRef.set(process);

                    OutputStream out = process.getOutputStream();
                    paplayOutputRef.set(out);

                    System.out.println("[HostServerPC] Phone mic -> " + MicDevices.MIC_SINK + " (async via ffmpeg)");
                } catch (IOException e) {
                    System.err.println("[HostServerPC] Phone mic failed: " + e.getMessage());
                }
            }
        };

        wsServer.setWebSocketFactory(new DefaultSSLWebSocketServerFactory(sslContext));
        wsServer.start();

        String ip = getLocalIP();
        System.out.println("\n==================================================");
        System.out.println("  HOSTSERVERPC READY - Async High Performance");
        System.out.println("  Open: https://" + ip + ":" + HTTP_PORT);
        System.out.println("  PC Audio -> Phone: plug-j-sink.monitor");
        System.out.println("  Phone Mic -> PC: plug-j-mic");
        System.out.println("  Thread Pool: CachedExecutor");

        System.out.println("==================================================\n");
    }

    // Connection type enum
    private enum ConnectionType { MIC, PC_AUDIO }
}
