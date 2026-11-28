import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.security.KeyStore;
import java.security.MessageDigest;
import java.util.*;
import java.util.concurrent.*;
import javax.net.ssl.*;

/**
 * Unified single-port HTTPS + Secure WebSocket (RFC 6455) server.
 *
 * Serving both the HTML page and WSS audio streams on the same port (8443)
 * ensures browsers with strict per-(host, port) self-signed certificate
 * exceptions (such as Firefox and Firefox-based Android browsers) automatically
 * trust WebSocket connections once the user accepts the certificate on the page.
 */
public class HttpsWsServer {

    private static final String WS_MAGIC_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    private static final int MAX_FRAME_SIZE = 16 * 1024 * 1024;

    public interface HttpHandler {
        /** Return HTML body for the requested path (without query string), or null for 404. */
        String handle(String path);
    }

    public interface WsHandler {
        void onOpen(WsConnection conn);
        void onBinary(WsConnection conn, byte[] data);
        void onClose(WsConnection conn);
        void onError(WsConnection conn, Exception ex);
    }

    public static final class WsConnection {
        private final SSLSocket socket;
        private final OutputStream out;
        private final String resource;
        private final Object writeLock = new Object();
        private volatile boolean open = true;

        WsConnection(SSLSocket socket, OutputStream out, String resource) {
            this.socket = socket;
            this.out = out;
            this.resource = resource;
        }

        public String getResource() {
            return resource;
        }

        public String getPath() {
            int q = resource.indexOf('?');
            return (q >= 0) ? resource.substring(0, q) : resource;
        }

        public boolean isOpen() {
            return open && !socket.isClosed();
        }

        public void sendBinary(byte[] data, int off, int len) throws IOException {
            sendFrame(0x82, data, off, len);
        }

        void sendPong(byte[] payload) throws IOException {
            sendFrame(0x8A, payload, 0, payload.length);
        }

        void sendCloseFrame() {
            try {
                sendFrame(0x88, new byte[0], 0, 0);
            } catch (IOException ignored) {
            }
        }

        private void sendFrame(int firstByte, byte[] data, int off, int len) throws IOException {
            synchronized (writeLock) {
                if (!open) return;
                out.write(firstByte);
                if (len < 126) {
                    out.write(len);
                } else if (len <= 0xFFFF) {
                    out.write(126);
                    out.write((len >>> 8) & 0xFF);
                    out.write(len & 0xFF);
                } else {
                    out.write(127);
                    long l = len;
                    for (int i = 7; i >= 0; i--) {
                        out.write((int) ((l >>> (i * 8)) & 0xFF));
                    }
                }
                if (len > 0) {
                    out.write(data, off, len);
                }
                out.flush();
            }
        }

        public void close() {
            if (!open) return;
            open = false;
            try {
                socket.close();
            } catch (IOException ignored) {
            }
        }
    }

    private final int port;
    private final SSLContext sslContext;
    private final HttpHandler httpHandler;
    private final WsHandler wsHandler;
    private final ExecutorService pool = Executors.newCachedThreadPool(r -> {
        Thread t = new Thread(r, "HttpsWsWorker");
        t.setDaemon(true);
        return t;
    });
    private volatile boolean running = false;
    private SSLServerSocket serverSocket;

    public HttpsWsServer(int port, SSLContext sslContext, HttpHandler httpHandler, WsHandler wsHandler) {
        this.port = port;
        this.sslContext = sslContext;
        this.httpHandler = httpHandler;
        this.wsHandler = wsHandler;
    }

    public void start() throws IOException {
        SSLServerSocketFactory factory = sslContext.getServerSocketFactory();
        serverSocket = (SSLServerSocket) factory.createServerSocket();
        serverSocket.setReuseAddress(true);
        serverSocket.bind(new InetSocketAddress(port));
        running = true;

        Thread acceptThread = new Thread(this::acceptLoop, "HttpsWsAccept-" + port);
        acceptThread.setDaemon(false);
        acceptThread.start();
    }

    private void acceptLoop() {
        while (running) {
            try {
                SSLSocket client = (SSLSocket) serverSocket.accept();
                pool.submit(() -> handleClient(client));
            } catch (IOException e) {
                if (running) {
                    System.err.println("[HttpsWsServer] Accept error: " + e.getMessage());
                }
            }
        }
    }

    private void handleClient(SSLSocket socket) {
        try {
            socket.setSoTimeout(15000);
            BufferedInputStream in = new BufferedInputStream(socket.getInputStream(), 16384);
            OutputStream out = new BufferedOutputStream(socket.getOutputStream(), 16384);

            String requestLine = readHttpLine(in);
            if (requestLine == null || requestLine.isEmpty()) {
                socket.close();
                return;
            }

            String[] parts = requestLine.split(" ");
            if (parts.length < 2) {
                socket.close();
                return;
            }
            String resource = parts[1];

            Map<String, String> headers = new HashMap<>();
            String line;
            while ((line = readHttpLine(in)) != null && !line.isEmpty()) {
                int colon = line.indexOf(':');
                if (colon > 0) {
                    String key = line.substring(0, colon).trim().toLowerCase(Locale.ROOT);
                    String val = line.substring(colon + 1).trim();
                    headers.put(key, val);
                }
            }

            String upgrade = headers.get("upgrade");
            String wsKey = headers.get("sec-websocket-key");
            if (upgrade != null && upgrade.equalsIgnoreCase("websocket") && wsKey != null && !wsKey.isEmpty()) {
                handleWebSocket(socket, in, out, resource, wsKey);
            } else {
                handleHttp(socket, out, resource);
            }
        } catch (javax.net.ssl.SSLException e) {
            // Normal when client probes or aborts self-signed TLS handshake
            try { socket.close(); } catch (IOException ignored) {}
        } catch (IOException e) {
            try { socket.close(); } catch (IOException ignored) {}
        }
    }

    private void handleHttp(SSLSocket socket, OutputStream out, String resource) throws IOException {
        try {
            int q = resource.indexOf('?');
            String path = (q >= 0) ? resource.substring(0, q) : resource;

            if ("/favicon.ico".equals(path)) {
                String resp = "HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n";
                out.write(resp.getBytes(StandardCharsets.US_ASCII));
                out.flush();
                return;
            }

            String body = (httpHandler != null) ? httpHandler.handle(path) : null;
            if (body == null) {
                byte[] msg = "Not Found".getBytes(StandardCharsets.UTF_8);
                String resp = "HTTP/1.1 404 Not Found\r\n" +
                    "Content-Type: text/plain; charset=UTF-8\r\n" +
                    "Content-Length: " + msg.length + "\r\n" +
                    "Connection: close\r\n\r\n";
                out.write(resp.getBytes(StandardCharsets.US_ASCII));
                out.write(msg);
                out.flush();
                return;
            }

            byte[] bytes = body.getBytes(StandardCharsets.UTF_8);
            String resp = "HTTP/1.1 200 OK\r\n" +
                "Content-Type: text/html; charset=UTF-8\r\n" +
                "Cache-Control: no-store\r\n" +
                "Content-Length: " + bytes.length + "\r\n" +
                "Connection: close\r\n\r\n";
            out.write(resp.getBytes(StandardCharsets.US_ASCII));
            out.write(bytes);
            out.flush();
        } finally {
            try { socket.close(); } catch (IOException ignored) {}
        }
    }

    private void handleWebSocket(SSLSocket socket, InputStream in, OutputStream out, String resource, String wsKey) {
        WsConnection conn = new WsConnection(socket, out, resource);
        try {
            MessageDigest sha1 = MessageDigest.getInstance("SHA-1");
            byte[] hash = sha1.digest((wsKey.trim() + WS_MAGIC_GUID).getBytes(StandardCharsets.US_ASCII));
            String acceptKey = Base64.getEncoder().encodeToString(hash);

            String handshakeResp = "HTTP/1.1 101 Switching Protocols\r\n" +
                "Upgrade: websocket\r\n" +
                "Connection: Upgrade\r\n" +
                "Sec-WebSocket-Accept: " + acceptKey + "\r\n\r\n";
            out.write(handshakeResp.getBytes(StandardCharsets.US_ASCII));
            out.flush();

            socket.setSoTimeout(0);
            socket.setTcpNoDelay(true);

            wsHandler.onOpen(conn);

            ByteArrayOutputStream fragBuf = null;
            int fragOpcode = 0;

            while (conn.isOpen()) {
                int b0 = in.read();
                if (b0 == -1) break;
                int b1 = in.read();
                if (b1 == -1) break;

                boolean fin = (b0 & 0x80) != 0;
                int opcode = b0 & 0x0F;
                boolean masked = (b1 & 0x80) != 0;
                long payloadLen = b1 & 0x7F;

                if (payloadLen == 126) {
                    int h = in.read();
                    int l = in.read();
                    if (h == -1 || l == -1) break;
                    payloadLen = ((h & 0xFF) << 8) | (l & 0xFF);
                } else if (payloadLen == 127) {
                    payloadLen = 0;
                    for (int i = 0; i < 8; i++) {
                        int b = in.read();
                        if (b == -1) { payloadLen = -1; break; }
                        payloadLen = (payloadLen << 8) | (b & 0xFF);
                    }
                    if (payloadLen < 0) break;
                }

                if (payloadLen < 0 || payloadLen > MAX_FRAME_SIZE) {
                    conn.sendCloseFrame();
                    break;
                }

                byte[] mask = null;
                if (masked) {
                    mask = new byte[4];
                    if (!readFully(in, mask, 0, 4)) break;
                }

                byte[] payload = new byte[(int) payloadLen];
                if (payloadLen > 0 && !readFully(in, payload, 0, (int) payloadLen)) break;

                if (masked) {
                    for (int i = 0; i < payload.length; i++) {
                        payload[i] = (byte) (payload[i] ^ mask[i & 3]);
                    }
                }

                if (opcode == 0x8) { // Close
                    conn.sendCloseFrame();
                    break;
                } else if (opcode == 0x9) { // Ping
                    conn.sendPong(payload);
                } else if (opcode == 0xA) { // Pong
                    // Ignore
                } else if (opcode == 0x2) { // Binary
                    if (fin && fragBuf == null) {
                        wsHandler.onBinary(conn, payload);
                    } else {
                        fragBuf = new ByteArrayOutputStream(payload.length * 2);
                        fragBuf.write(payload);
                        fragOpcode = opcode;
                        if (fin) {
                            wsHandler.onBinary(conn, fragBuf.toByteArray());
                            fragBuf = null;
                        }
                    }
                } else if (opcode == 0x0) { // Continuation
                    if (fragBuf != null) {
                        fragBuf.write(payload);
                        if (fin) {
                            if (fragOpcode == 0x2) {
                                wsHandler.onBinary(conn, fragBuf.toByteArray());
                            }
                            fragBuf = null;
                        }
                    }
                }
            }
        } catch (Exception e) {
            if (conn.isOpen()) {
                wsHandler.onError(conn, e);
            }
        } finally {
            conn.close();
            wsHandler.onClose(conn);
        }
    }

    private static String readHttpLine(InputStream in) throws IOException {
        ByteArrayOutputStream buf = new ByteArrayOutputStream(128);
        int b;
        while ((b = in.read()) != -1) {
            if (b == '\n') {
                byte[] raw = buf.toByteArray();
                int len = raw.length;
                if (len > 0 && raw[len - 1] == '\r') len--;
                return new String(raw, 0, len, StandardCharsets.US_ASCII);
            }
            if (buf.size() > 8192) throw new IOException("HTTP header line too long");
            buf.write(b);
        }
        return (buf.size() > 0) ? buf.toString("US-ASCII") : null;
    }

    private static boolean readFully(InputStream in, byte[] buf, int off, int len) throws IOException {
        int total = 0;
        while (total < len) {
            int n = in.read(buf, off + total, len - total);
            if (n == -1) return false;
            total += n;
        }
        return true;
    }

    /** Extract ?rate=<hz> from a WebSocket resource path, clamped to [8000, 192000]. */
    public static int parseQueryRate(String resource, int defaultRate) {
        if (resource == null) return defaultRate;
        int q = resource.indexOf('?');
        if (q < 0) return defaultRate;
        String query = resource.substring(q + 1);
        for (String param : query.split("&")) {
            if (param.startsWith("rate=")) {
                try {
                    int rate = Integer.parseInt(param.substring(5).trim());
                    if (rate >= 8000 && rate <= 192000) {
                        return rate;
                    }
                } catch (NumberFormatException ignored) {
                }
            }
        }
        return defaultRate;
    }

    /** Load JKS keystore from -Dkeystore.path (default: keystore.jks) and create a TLS SSLContext. */
    public static SSLContext createSSLContext() throws Exception {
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

    /** Resolve the primary LAN IP address (falls back to 127.0.0.1). */
    public static String getLocalIP() {
        try (DatagramSocket socket = new DatagramSocket()) {
            socket.connect(InetAddress.getByName("8.8.8.8"), 10002);
            return socket.getLocalAddress().getHostAddress();
        } catch (Exception e) {
            return "127.0.0.1";
        }
    }
}
