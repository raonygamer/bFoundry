package dev.raony.brunner;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.List;
import java.util.stream.Stream;

public final class MediaArchivesTest {
    private static List<Path> entries(Path mods) throws Exception {
        try (Stream<Path> stream = Files.list(mods)) {
            return stream.toList();
        }
    }

    public static void main(String[] args) throws Exception {
        Path root = Files.createTempDirectory("archive-links");
        Path mods = Files.createDirectory(root.resolve("mods"));
        Path media = Files.createDirectory(root.resolve("media"));
        Path old = Files.createDirectory(root.resolve("archive-packages"));
        Path privateFile = Files.writeString(mods.resolve("archive-local.bmod"), "installed");
        Path first = Files.writeString(media.resolve("one.BMOD"), "original");
        Path second = Files.writeString(media.resolve("two.bpack"), "another");
        Files.createSymbolicLink(mods.resolve("archive-old"), old.resolve("removed"));
        MediaArchives.sync(media, mods);
        if (entries(mods).size() != 3 || !Files.exists(privateFile)) {
            throw new AssertionError("Missing package or stale cache link");
        }
        for (Path link : entries(mods)) {
            if (link.equals(privateFile)) continue;
            if (!Files.isSymbolicLink(link) || !Files.readSymbolicLink(link).getParent().equals(media)) {
                throw new AssertionError("Archive was copied");
            }
        }
        Files.delete(first);
        Files.writeString(second, "changed");
        MediaArchives.sync(media, mods);
        if (entries(mods).size() != 2) throw new AssertionError("Removed package remained installed");
        for (Path link : entries(mods)) {
            if (!link.equals(privateFile) && !Files.readString(link).equals("changed")) {
                throw new AssertionError("Stale media data");
            }
            Files.delete(link);
        }
        Files.delete(second);
        Files.delete(media);
        Files.delete(old);
        Files.delete(mods);
        Files.delete(root);
    }
}
