import java.io.*;
import java.net.*;
import java.security.*;
import javax.net.ssl.*;
import java.util.concurrent.*;
import java.util.concurrent.atomic.*;

/**
 * HostServerPC - High Performance Bidirectional Audio Streaming
 *
 * Serves HTTPS and WSS on the same port (8443) for full compatibility with
 * Firefox, Firefox-based Android browsers, and Chromium.
 */
public class HostServerPC {

    private static final int HTTP_PORT = 8443;

    // Thread pool for audio capture setup/cleanup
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
        "    <meta charset=\"UTF-8\">\n" +
        "    <title>j-micx PC Audio + Mic</title>\n" +
        "    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n" +
        "    <style>\n" +
        "        body { font-family: sans-serif; text-align: center; padding: 20px; background: #121212; color: #eee; }\n" +
        "        button { padding: 20px 40px; font-size: 22px; cursor: pointer; background: #28a745; color: white; border: none; border-radius: 15px; margin: 10px; }\n" +
        "        .stop { background: #dc3545; }\n" +
        "        .status { margin-top: 20px; font-size: 14px; color: #aaa; word-break: break-word; }\n" +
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
        "        var socket = null, audioCtx = null, scriptNode = null;\n" +
        "        var playing = false, recording = false;\n" +
        "        var audioQ = [];\n" +
        "        var readPos = 0;\n" +
        "        var bufferTarget = 10;\n" +
        "        var micSocket = null, micStream = null, micProcessor = null, micGain = null, micContext = null;\n" +
        "        var wsProto = (location.protocol === 'https:') ? 'wss://' : 'ws://';\n" +
        "\n" +
        "        function togglePlay() { playing ? stopPlay(false) : startPlay(); }\n" +
        "        function toggleMic() { recording ? stopMic(false) : startMic(); }\n" +
        "\n" +
        "        async function startPlay() {\n" +
        "            try {\n" +
        "                statusPlay('Connecting...');\n" +
        "                audioQ = []; readPos = 0;\n" +
        "                // Create & resume AudioContext inside user gesture for Firefox autoplay policy\n" +
        "                var AudioCtx = window.AudioContext || window.webkitAudioContext;\n" +
        "                try {\n" +
        "                    audioCtx = new AudioCtx({ sampleRate: 48000, latencyHint: 'playback' });\n" +
        "                } catch (e) {\n" +
        "                    audioCtx = new AudioCtx();\n" +
        "                }\n" +
        "                if (audioCtx.state === 'suspended') {\n" +
        "                    await audioCtx.resume();\n" +
        "                }\n" +
        "\n" +
        "                socket = new WebSocket(wsProto + location.host + '/ws');\n" +
        "                socket.binaryType = 'arraybuffer';\n" +
        "                socket.onopen = () => statusPlay('Buffering...');\n" +
        "                socket.onclose = () => { statusPlay('Disconnected'); stopPlay(true); };\n" +
        "                socket.onerror = () => { statusPlay('WebSocket connection error'); stopPlay(true); };\n" +
        "                socket.onmessage = (e) => {\n" +
        "                    if (e.data instanceof ArrayBuffer) {\n" +
        "                        audioQ.push(new Int16Array(e.data));\n" +
        "                        if (!playing && audioQ.length >= bufferTarget) {\n" +
        "                            playing = true;\n" +
        "                            statusPlay('Playing...');\n" +
        "                            document.getElementById('btnPlay').innerText = 'Stop';\n" +
        "                            document.getElementById('btnPlay').classList.add('stop');\n" +
        "                            initAudio();\n" +
        "                        }\n" +
        "                        while (audioQ.length > 25) audioQ.shift();\n" +
        "                    }\n" +
        "                };\n" +
        "            } catch (err) {\n" +
        "                statusPlay('Error: ' + err.message);\n" +
        "                stopPlay(true);\n" +
        "            }\n" +
        "        }\n" +
        "\n" +
        "        function initAudio() {\n" +
        "            if (!audioCtx) return;\n" +
        "            if (audioCtx.state === 'suspended') audioCtx.resume();\n" +
        "            scriptNode = audioCtx.createScriptProcessor(16384, 1, 1);\n" +
        "            var step = 48000 / (audioCtx.sampleRate || 48000);\n" +
        "            scriptNode.onaudioprocess = (e) => {\n" +
        "                var out = e.outputBuffer.getChannelData(0);\n" +
        "                for (var i = 0; i < out.length; i++) {\n" +
        "                    if (audioQ.length > 0) {\n" +
        "                        var chunk = audioQ[0];\n" +
        "                        var idx = Math.floor(readPos);\n" +
        "                        if (idx < chunk.length) {\n" +
        "                            out[i] = chunk[idx] / 32768.0;\n" +
        "                            readPos += step;\n" +
        "                        } else {\n" +
        "                            readPos -= chunk.length;\n" +
        "                            audioQ.shift();\n" +
        "                            if (audioQ.length > 0 && Math.floor(readPos) < audioQ[0].length) {\n" +
        "                                out[i] = audioQ[0][Math.floor(readPos)] / 32768.0;\n" +
        "                                readPos += step;\n" +
        "                            } else {\n" +
        "                                readPos = 0;\n" +
        "                                out[i] = 0;\n" +
        "                            }\n" +
        "                        }\n" +
        "                    } else {\n" +
        "                        out[i] = 0;\n" +
        "                    }\n" +
        "                }\n" +
        "            };\n" +
        "            scriptNode.connect(audioCtx.destination);\n" +
        "        }\n" +
        "\n" +
        "        function stopPlay(keepStatus) {\n" +
        "            if (socket) {\n" +
        "                var s = socket; socket = null;\n" +
        "                s.onopen = s.onclose = s.onerror = s.onmessage = null;\n" +
        "                try { s.close(); } catch (e) {}\n" +
        "            }\n" +
        "            if (scriptNode) {\n" +
        "                try { scriptNode.disconnect(); } catch (e) {}\n" +
        "                scriptNode.onaudioprocess = null;\n" +
        "                scriptNode = null;\n" +
        "            }\n" +
        "            if (audioCtx) {\n" +
        "                var c = audioCtx; audioCtx = null;\n" +
        "                try { c.close(); } catch (e) {}\n" +
        "            }\n" +
        "            playing = false; audioQ = []; readPos = 0;\n" +
        "            document.getElementById('btnPlay').innerText = 'Start';\n" +
        "            document.getElementById('btnPlay').classList.remove('stop');\n" +
        "            if (!keepStatus) statusPlay('Stopped');\n" +
        "        }\n" +
        "\n" +
        "        async function startMic() {\n" +
        "            try {\n" +
        "                if (!navigator.mediaDevices || !navigator.mediaDevices.getUserMedia) {\n" +
        "                    statusMic('Error: Microphone API requires HTTPS.');\n" +
        "                    return;\n" +
        "                }\n" +
        "                statusMic('Requesting mic...');\n" +
        "                // Native sampleRate & creation inside user gesture for Firefox\n" +
        "                var AudioCtx = window.AudioContext || window.webkitAudioContext;\n" +
        "                micContext = new AudioCtx();\n" +
        "                if (micContext.state === 'suspended') {\n" +
        "                    await micContext.resume();\n" +
        "                }\n" +
        "                try {\n" +
        "                    micStream = await navigator.mediaDevices.getUserMedia({\n" +
        "                        audio: { echoCancellation: false, noiseSuppression: false, autoGainControl: false }\n" +
        "                    });\n" +
        "                } catch (constraintErr) {\n" +
        "                    micStream = await navigator.mediaDevices.getUserMedia({ audio: true });\n" +
        "                }\n" +
        "                statusMic('Connecting...');\n" +
        "                var rate = Math.round(micContext.sampleRate || 44100);\n" +
        "                micSocket = new WebSocket(wsProto + location.host + '/mic?rate=' + rate);\n" +
        "                micSocket.binaryType = 'arraybuffer';\n" +
        "                micSocket.onopen = async () => {\n" +
        "                    try {\n" +
        "                        if (micContext && micContext.state === 'suspended') {\n" +
        "                            await micContext.resume();\n" +
        "                        }\n" +
        "                        var source = micContext.createMediaStreamSource(micStream);\n" +
        "                        micProcessor = micContext.createScriptProcessor(2048, 1, 1);\n" +
        "                        micGain = micContext.createGain();\n" +
        "                        micGain.gain.value = 0;\n" +
        "                        source.connect(micProcessor);\n" +
        "                        micProcessor.connect(micGain);\n" +
        "                        micGain.connect(micContext.destination);\n" +
        "                        micProcessor.onaudioprocess = (e) => {\n" +
        "                            if (micSocket && micSocket.readyState === WebSocket.OPEN) {\n" +
        "                                var input = e.inputBuffer.getChannelData(0);\n" +
        "                                var buffer = new Int16Array(input.length);\n" +
        "                                for (var i = 0; i < input.length; i++) {\n" +
        "                                    var s = Math.max(-1, Math.min(1, input[i]));\n" +
        "                                    buffer[i] = s < 0 ? s * 0x8000 : s * 0x7FFF;\n" +
        "                                }\n" +
        "                                micSocket.send(buffer.buffer);\n" +
        "                            }\n" +
        "                        };\n" +
        "                        recording = true;\n" +
        "                        document.getElementById('btnMic').innerText = 'Stop Mic';\n" +
        "                        document.getElementById('btnMic').classList.add('stop');\n" +
        "                        statusMic('Streaming mic (' + rate + ' Hz)...');\n" +
        "                    } catch (err) {\n" +
        "                        statusMic('Audio error: ' + err.message);\n" +
        "                        stopMic(true);\n" +
        "                    }\n" +
        "                };\n" +
        "                micSocket.onclose = () => { statusMic('Disconnected'); stopMic(true); };\n" +
        "                micSocket.onerror = () => { statusMic('WebSocket connection error'); stopMic(true); };\n" +
        "            } catch (err) {\n" +
        "                statusMic('Error: ' + err.message);\n" +
        "                stopMic(true);\n" +
        "            }\n" +
        "        }\n" +
        "\n" +
        "        function stopMic(keepStatus) {\n" +
        "            if (micProcessor) {\n" +
        "                try { micProcessor.disconnect(); } catch (e) {}\n" +
        "                micProcessor.onaudioprocess = null;\n" +
        "                micProcessor = null;\n" +
        "            }\n" +
        "            if (micGain) {\n" +
        "                try { micGain.disconnect(); } catch (e) {}\n" +
        "                micGain = null;\n" +
        "            }\n" +
        "            if (micContext) {\n" +
        "                var c = micContext; micContext = null;\n" +
        "                try { c.close(); } catch (e) {}\n" +
        "            }\n" +
        "            if (micStream) {\n" +
        "                micStream.getTracks().forEach(t => t.stop());\n" +
        "                micStream = null;\n" +
        "            }\n" +
        "            if (micSocket) {\n" +
        "                var s = micSocket; micSocket = null;\n" +
        "                s.onopen = s.onclose = s.onerror = s.onmessage = null;\n" +
        "                try { s.close(); } catch (e) {}\n" +
        "            }\n" +
        "            recording = false;\n" +
        "            document.getElementById('btnMic').innerText = 'Start Mic';\n" +
        "            document.getElementById('btnMic').classList.remove('stop');\n" +
        "            if (!keepStatus) statusMic('Stopped');\n" +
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
            path -> {
                if ("/test".equals(path)) {
                    return "<html><body><h1>SSL OK</h1><p><a href=\"/\">Back</a></p></body></html>";
                }
                return HTML_PAGE;
            },
            new HttpsWsServer.WsHandler() {
                private final ConcurrentMap<HttpsWsServer.WsConnection, ConnectionType> connections =
                    new ConcurrentHashMap<>();
                private final AtomicReference<Process> parecProcessRef = new AtomicReference<>();
                private final AtomicReference<Process> paplayProcessRef = new AtomicReference<>();
                private final AtomicReference<OutputStream> paplayOutputRef = new AtomicReference<>();
                private volatile Thread pcAudioThread = null;

                @Override
                public void onOpen(HttpsWsServer.WsConnection conn) {
                    boolean isMic = "/mic".equals(conn.getPath());
                    int rate = HttpsWsServer.parseQueryRate(conn.getResource(), 44100);
                    connections.put(conn, isMic ? ConnectionType.MIC : ConnectionType.PC_AUDIO);
                    System.out.println("[HostServerPC] " + (isMic ? "Mic (" + rate + " Hz)" : "PC-Audio") + " connected");

                    if (isMic) {
                        startPhoneMic(rate);
                    } else {
                        audioExecutor.submit(() -> startPcAudioCapture(conn));
                    }
                }

                @Override
                public void onBinary(HttpsWsServer.WsConnection conn, byte[] data) {
                    ConnectionType type = connections.get(conn);
                    if (type == ConnectionType.MIC) {
                        OutputStream out = paplayOutputRef.get();
                        if (out != null) {
                            try {
                                out.write(data);
                                out.flush();
                            } catch (IOException e) {
                                System.err.println("[HostServerPC] Mic write error: " + e.getMessage());
                            }
                        }
                    }
                }

                @Override
                public void onClose(HttpsWsServer.WsConnection conn) {
                    ConnectionType type = connections.remove(conn);
                    System.out.println("[HostServerPC] " + type + " disconnected");

                    audioExecutor.submit(() -> {
                        if (type == ConnectionType.MIC) {
                            cleanupMic();
                        } else if (type == ConnectionType.PC_AUDIO) {
                            cleanupPcAudio();
                        }
                    });
                }

                @Override
                public void onError(HttpsWsServer.WsConnection conn, Exception ex) {
                    System.err.println("[HostServerPC] Error: " + ex.getMessage());
                }

                private void cleanupPcAudio() {
                    Process p = parecProcessRef.getAndSet(null);
                    if (p != null) { p.destroy(); }
                    Thread t = pcAudioThread;
                    if (t != null) { t.interrupt(); pcAudioThread = null; }
                }

                private void cleanupMic() {
                    OutputStream out = paplayOutputRef.getAndSet(null);
                    if (out != null) {
                        try { out.close(); } catch (Exception ignored) {}
                    }
                    Process p = paplayProcessRef.getAndSet(null);
                    if (p != null) { p.destroy(); }
                }

                private void startPcAudioCapture(HttpsWsServer.WsConnection conn) {
                    cleanupPcAudio();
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

                        System.out.println("[HostServerPC] Streaming PC audio");

                        pcAudioThread = new Thread(() -> {
                            byte[] data = new byte[8192];
                            int count = 0;

                            try {
                                while (parecProcessRef.get() != null && conn.isOpen() && !Thread.interrupted()) {
                                    int bytesRead = input.read(data);
                                    if (bytesRead > 0) {
                                        count++;
                                        if ((count & 63) == 0) {
                                            System.out.println("[HostServerPC] PC Audio #" + count);
                                        }
                                        conn.sendBinary(data, 0, bytesRead);
                                    } else if (bytesRead == -1) {
                                        break;
                                    }
                                }
                            } catch (IOException e) {
                                if (e.getMessage() != null && !e.getMessage().contains("Interrupted")) {
                                    System.err.println("[HostServerPC] PC audio error: " + e.getMessage());
                                }
                            }
                        }, "PcAudioCapture");
                        pcAudioThread.setDaemon(true);
                        pcAudioThread.setPriority(Thread.NORM_PRIORITY + 1);
                        pcAudioThread.start();

                    } catch (Exception e) {
                        System.err.println("[HostServerPC] PC audio failed: " + e.getMessage());
                        conn.close();
                    }
                }

                private void startPhoneMic(int rate) {
                    cleanupMic();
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
                        ProcessBuilder pb = new ProcessBuilder(cmd);
                        Process process = pb.start();
                        paplayProcessRef.set(process);
                        paplayOutputRef.set(process.getOutputStream());

                        System.out.println("[HostServerPC] Phone mic -> " + MicDevices.MIC_SINK + " (" + rate + " Hz via ffmpeg)");
                    } catch (IOException e) {
                        System.err.println("[HostServerPC] Phone mic failed: " + e.getMessage());
                    }
                }
            }
        );

        server.start();

        String ip = getLocalIP();
        System.out.println("\n==================================================");
        System.out.println("  HOSTSERVERPC READY (Unified HTTPS + WSS)");
        System.out.println("  Open: https://" + ip + ":" + HTTP_PORT);
        System.out.println("  PC Audio -> Phone: plug-j-sink.monitor");
        System.out.println("  Phone Mic -> PC: plug-j-mic");
        System.out.println("==================================================\n");
    }

    private enum ConnectionType { MIC, PC_AUDIO }
}
