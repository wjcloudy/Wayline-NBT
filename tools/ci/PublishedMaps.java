package dev.wayline;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.PublicKey;

/** Runs the companion's downloader against the public release without a token or phone. */
public final class PublishedMaps {
    private static final NbtPack.Progress PROGRESS = (file, read, total) -> {
        if (read < 0 || read > total) throw new AssertionError("Invalid progress");
    };

    private static File fetch(MapDownload.Fetch source, File cache, MapCatalogue.Asset asset,
                              String title) throws Exception {
        for (int attempt = 1; ; attempt++) {
            try {
                return MapDownload.fetch(source, cache, asset, title, PROGRESS);
            } catch (MapDownload.Integrity bad) {
                throw bad;
            } catch (IOException interrupted) {
                if (attempt == 3) throw interrupted;
                Thread.sleep(1000L * attempt);
            }
        }
    }

    private static void stage(Path output, String name, File source) throws IOException {
        Files.createLink(output.resolve(name), source.toPath());
    }

    public static void main(String[] args) throws Exception {
        if (args.length != 1) throw new IllegalArgumentException("Supply an empty staging folder");
        Path output = Files.createDirectories(Path.of(args[0]));
        File cache = Files.createDirectories(output.resolve("cache")).toFile();
        Path keys = Path.of("android-auto/app/src/main/res/raw");
        PublicKey key = MapCatalogue.key(Files.newInputStream(keys.resolve("map_key.pem")));
        MapCatalogue bundled = new MapCatalogue(Files.readString(keys.resolve("map_catalogue.txt")), key);
        MapDownload.Fetch online = new MapDownload.GitHub();
        MapCatalogue latest = new MapCatalogue(MapDownload.catalogue(online), key);
        latest.checkUpgrade(bundled);
        if (!latest.text.equals(Files.readString(Path.of("maps/catalogue-v2.txt"))))
            throw new IOException("Published catalogue differs from this checkout");
        if (!latest.available.keySet().equals(bundled.available.keySet()))
            throw new IOException("Review region changes against the bundled catalogue");

        System.out.println("Signed public map catalogue " + latest.serial);
        MapDownload.Fetch offline = (path, accept) -> {
            throw new AssertionError("Attempted download while offline");
        };
        for (MapCatalogue.Edition edition : latest.available.values()) {
            String name = edition.stem();
            MapCatalogue.Edition expected = bundled.available.get(edition.area.code);
            if (!name.equals(expected.stem()) || !edition.zip.sha.equals(expected.zip.sha)
                    || !edition.roads.sha.equals(expected.roads.sha))
                throw new IOException("Map content changed for " + edition.area.name + ". Update the bundled catalogue.");
            System.out.println("Checking " + name + " with the companion");
            File zip = fetch(online, cache, edition.zip, name);
            File roads = fetch(online, cache, edition.roads, name + " roads");
            edition.validate(new NbtPack(() -> new FileInputStream(zip), PROGRESS),
                             new NbtPack(() -> new FileInputStream(roads), PROGRESS));
            MapDownload.fetch(offline, cache, edition.zip, name, PROGRESS);
            MapDownload.fetch(offline, cache, edition.roads, name + " roads", PROGRESS);
            stage(output, name + ".zip", zip);
            stage(output, name + ".wlg", roads);
            System.out.println("PASS public download and offline verification, " + edition.size(true) + " bytes");
        }
    }
}
