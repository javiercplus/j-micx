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
import com.google.zxing.BarcodeFormat;
import com.google.zxing.WriterException;
import com.google.zxing.client.j2se.MatrixToImageWriter;
import com.google.zxing.common.BitMatrix;
import com.google.zxing.qrcode.QRCodeWriter;

public class HostServer {

    private static final int HTTP_PORT = 8443;
    private static final int WS_PORT = 8444;
    private static final String SINK_NAME = System.getProperty("sinkName", "j-micx-sink");

    // Embedded HTML Page with QR code display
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
        "        .qr-container { margin: 30px auto; max-width: 320px; }\n" +
        "        .qr-container img { border: 4px solid #28a745; border-radius: 10px; }\n" +
        "        .qr-text { color: #0ff; margin-top: 15px; font-size: 14px; }\n" +
        "        .warning { color: #888; font-size: 12px; margin-top: 8px; }\n" +
        "    </style>\n" +
        "</head>\n" +
        "<body>\n" +
        "    <h1>j-micx Audio Stream</h1>\n" +
        "    <button id=\"btn\" onclick=\"toggleMic()\">Start</button>\n" +
        "    <div id=\"status\" class=\"status\">Ready</div>\n" +
        "    <div class=\"qr-container\">\n" +
        "        <img src=\"/qr.png\" alt=\"Scan to connect\" width=\"300\" height=\"300\">\n" +
        "        <div class=\"qr-text\">Scan QR to connect from another device</div>\n" +
        "        <div class=\"warning\">(Accept self-signed certificate warning)</div>\n" +
        "    </div>\n" +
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

    // Generate QR code as PNG bytes
    private static byte[] generateQRCode(String text, int size) throws WriterException, IOException {
        QRCodeWriter qrWriter = new QRCodeWriter();
        BitMatrix matrix = qrWriter.encode(text, BarcodeFormat.QR_CODE, size, size);
        ByteArrayOutputStream baos = new ByteArrayOutputStream();
        MatrixToImageWriter.writeToStream(matrix, "PNG", baos);
        return baos.toByteArray();
    }

    public static void main(String[] args) throws Exception {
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

        // Serve QR code image
        httpsServer.createContext("/qr.png", exchange -> {
            try {
                byte[] qrData = generateQRCode(serverURL, 300);
                exchange.getResponseHeaders().set("Content-Type", "image/png");
                exchange.getResponseHeaders().set("Cache-Control", "no-cache");
                exchange.sendResponseHeaders(200, qrData.length);
                try (OutputStream os = exchange.getResponseBody()) {
                    os.write(qrData);
                }
            } catch (Exception e) {
                String error = "Error generating QR: " + e.getMessage();
                byte[] response = error.getBytes();
                exchange.getResponseHeaders().set("Content-Type", "text/plain");
                exchange.sendResponseHeaders(500, response.length);
                try (OutputStream os = exchange.getResponseBody()) {
                    os.write(response);
                }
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
                } catch (IOException e) {
                    System.err.println("Failed to start paplay: " + e.getMessage());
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
                        System.err.println("Error writing to paplay: " + e.getMessage());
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
