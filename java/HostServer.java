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
    private static final String SINK_NAME = System.getProperty("sinkName", "j-micx-sink");
    private static final boolean SHARE_AUDIO = Boolean.getBoolean("shareAudio");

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
        String serverURL = "https://" + getLocalIP() + ":" + HTTP_PORT + "/";

        // Load HTML page
        String htmlContent = new String(java.nio.file.Files.readAllBytes(
            java.nio.file.Paths.get("java/stream.html")), "UTF-8");

        // 1. Setup HTTPS Server for serving HTML
        HttpsServer httpsServer = HttpsServer.create(new InetSocketAddress(HTTP_PORT), 0);
        httpsServer.setHttpsConfigurator(new HttpsConfigurator(sslContext));

        httpsServer.createContext("/", exchange -> {
            byte[] response = htmlContent.getBytes("UTF-8");
            exchange.getResponseHeaders().set("Content-Type", "text/html");
            exchange.sendResponseHeaders(200, response.length);
            try (OutputStream os = exchange.getResponseBody()) {
                os.write(response);
            }
        });

        httpsServer.setExecutor(null);
        httpsServer.start();

        // 2. Setup Secure WebSocket Server for Audio
        WebSocketServer wsServer = new WebSocketServer(new InetSocketAddress(WS_PORT)) {
            private Process paplayProcess = null;
            private OutputStream paplayInput = null;
            private Process parecProcess = null;
            private InputStream parecInput = null;

            @Override
            public void onOpen(WebSocket conn, ClientHandshake handshake) {
                System.out.println("Client connected (WebSocket).");
            }

            @Override
            public void onClose(WebSocket conn, int code, String reason, boolean remote) {
                System.out.println("Client disconnected.");
                cleanup(conn);
            }

            @Override
            public void onMessage(WebSocket conn, String message) {
                // Handle JSON commands from client
                if (message.contains("request_pc_audio") && SHARE_AUDIO) {
                    startPcAudioCapture(conn);
                }
            }

            @Override
            public void onMessage(WebSocket conn, ByteBuffer message) {
                // Audio data from phone mic -> play on PC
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
                System.out.println("WebSocket server started on port " + WS_PORT);
            }

            private void cleanup(WebSocket conn) {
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
                    System.out.println("Started paplay for phone audio");
                } catch (IOException e) {
                    System.err.println("Failed to start paplay: " + e.getMessage());
                }
            }

            private void startPcAudioCapture(WebSocket conn) {
                if (parecProcess != null) return; // Already running

                try {
                    String[] cmd = {
                        "parec",
                        "--device", SINK_NAME + ".monitor",
                        "--raw",
                        "--format=s16le",
                        "--rate=44100",
                        "--channels=1"
                    };
                    parecProcess = new ProcessBuilder(cmd).start();
                    parecInput = parecProcess.getInputStream();

                    System.out.println("Started PC audio capture");

                    // Read PC audio and send to client
                    Thread captureThread = new Thread(() -> {
                        byte[] buffer = new byte[4096];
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
                            System.err.println("PC audio capture error: " + e.getMessage());
                        }
                    });
                    captureThread.start();

                } catch (IOException e) {
                    System.err.println("Failed to start PC audio capture: " + e.getMessage());
                }
            }
        };

        wsServer.setWebSocketFactory(new DefaultSSLWebSocketServerFactory(sslContext));
        wsServer.start();

        // Output Status
        String ip = getLocalIP();
        System.out.println("\n==================================================");
        System.out.println("  SERVER READY");
        System.out.println("  Open on your phone: https://" + ip + ":" + HTTP_PORT);
        if (SHARE_AUDIO) {
            System.out.println("  PC Audio Sharing: ENABLED");
        }
        System.out.println("==================================================\n");
    }
}
