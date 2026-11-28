import java.io.*;
import java.util.*;

/**
 * Ensures the PulseAudio virtual devices used for the phone microphone exist.
 *
 * The phone mic PCM stream is played by ffmpeg into the plug-j-sink null sink.
 * A remap source (plug-j-mic) exposes the sink's monitor as a regular input
 * source that PC applications can record from.
 *
 * These devices MUST exist BEFORE ffmpeg starts: on PipeWire/PulseAudio a
 * playback stream that targets a non-existent sink silently falls back to the
 * DEFAULT sink, so the phone mic audio would be heard on the speakers or
 * headphones instead of only reaching plug-j-mic.
 *
 * The server creates the devices only if they are missing (e.g. the GUI driver
 * was not activated) and unloads only what it created, so it never conflicts
 * with the GUI's DeviceManager.
 */
public class MicDevices {

    public static final String MIC_SINK = "plug-j-sink";
    public static final String PHONE_MIC_SINK = "plug-j-mic";

    // Legacy feed sink from an older build (plug-j-mic used to be fed from its
    // monitor). It is no longer created; it is only removed so no extra device
    // shows up in the user's audio settings.
    private static final String LEGACY_FEED_SINK = "plug-j-mic-buffer";

    private static final List<String> loadedModules = new ArrayList<>();

    /** Create the mic sink + virtual mic source if they are missing. */
    public static synchronized void ensure() {
        // Remove any leftover legacy feed sink from an older build.
        if (sinkExists(LEGACY_FEED_SINK)) {
            unloadSinkByName(LEGACY_FEED_SINK);
        }
        if (!sinkExists(MIC_SINK)) {
            String id = pactl("load-module", "module-null-sink",
                    "sink_name=" + MIC_SINK,
                    "sink_properties=device.description=" + MIC_SINK);
            if (id != null) loadedModules.add(id);
        }
        // Migration: a plug-j-mic left over from an older build may still be wired
        // to plug-j-mic-buffer.monitor. Recreate it so it follows plug-j-sink.monitor.
        if (sourceExists(PHONE_MIC_SINK) && !sourceWiredToSink()) {
            unloadRemapSource();
        }
        if (!sourceExists(PHONE_MIC_SINK)) {
            String id = pactl("load-module", "module-remap-source",
                    "master=" + MIC_SINK + ".monitor",
                    "source_name=" + PHONE_MIC_SINK,
                    "source_properties=device.description=" + PHONE_MIC_SINK);
            if (id != null) loadedModules.add(id);
        }
    }

    /** True if the existing plug-j-mic remap source is fed by plug-j-sink.monitor. */
    private static boolean sourceWiredToSink() {
        try {
            Process p = new ProcessBuilder("pactl", "list", "modules", "short").start();
            String out = readAll(p.getInputStream());
            p.waitFor();
            for (String line : out.split("\n")) {
                if (line.contains("module-remap-source") && line.contains("source_name=" + PHONE_MIC_SINK)) {
                    return line.contains("master=" + MIC_SINK + ".monitor");
                }
            }
            return false;
        } catch (Exception e) {
            return false;
        }
    }

    /** Unload any existing module that defines source_name=plug-j-mic. */
    private static void unloadRemapSource() {
        try {
            Process p = new ProcessBuilder("pactl", "list", "modules", "short").start();
            String out = readAll(p.getInputStream());
            p.waitFor();
            for (String line : out.split("\n")) {
                if (line.contains("module-remap-source") && line.contains("source_name=" + PHONE_MIC_SINK)) {
                    String[] fields = line.split("\t");
                    if (fields.length > 0) pactl("unload-module", fields[0].trim());
                    break;
                }
            }
        } catch (Exception e) {
        }
    }

    /** Unload any null sink with the given sink_name (used for legacy cleanup). */
    private static void unloadSinkByName(String sinkName) {
        try {
            Process p = new ProcessBuilder("pactl", "list", "modules", "short").start();
            String out = readAll(p.getInputStream());
            p.waitFor();
            for (String line : out.split("\n")) {
                if (line.contains("module-null-sink") && line.contains("sink_name=" + sinkName)) {
                    String[] fields = line.split("\t");
                    if (fields.length > 0) pactl("unload-module", fields[0].trim());
                    break;
                }
            }
        } catch (Exception e) {
        }
    }

    /** Unload only the modules this process created (if any). */
    public static synchronized void cleanup() {
        for (String id : loadedModules) {
            pactl("unload-module", id);
        }
        loadedModules.clear();
    }

    private static boolean sinkExists(String name) {
        return pactlListHas("sinks", name);
    }

    private static boolean sourceExists(String name) {
        return pactlListHas("sources", name);
    }

    private static boolean pactlListHas(String what, String name) {
        try {
            Process p = new ProcessBuilder("pactl", "list", what, "short").start();
            String out = readAll(p.getInputStream());
            p.waitFor();
            for (String line : out.split("\n")) {
                if (line.contains("\t" + name + "\t")) return true;
            }
            return false;
        } catch (Exception e) {
            return false;
        }
    }

    private static String pactl(String... args) {
        try {
            List<String> cmd = new ArrayList<>(args.length + 1);
            cmd.add("pactl");
            Collections.addAll(cmd, args);
            Process p = new ProcessBuilder(cmd).start();
            String out = readAll(p.getInputStream());
            p.waitFor();
            String id = out.trim();
            return id.isEmpty() ? null : id;
        } catch (Exception e) {
            return null;
        }
    }

    /** Read all bytes from a stream (Java 8 compatible). */
    private static String readAll(InputStream in) throws IOException {
        ByteArrayOutputStream buffer = new ByteArrayOutputStream();
        byte[] chunk = new byte[4096];
        int n;
        while ((n = in.read(chunk)) != -1) {
            buffer.write(chunk, 0, n);
        }
        return buffer.toString("UTF-8");
    }
}
