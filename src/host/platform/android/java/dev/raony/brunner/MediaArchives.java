package dev.raony.brunner;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.DirectoryStream;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Locale;
import java.util.UUID;

import static java.nio.file.LinkOption.NOFOLLOW_LINKS;

// The native package reader owns ZIP validation and platform selection. Publish
// a link to each media archive so replacements are visible on the next launch.
final class MediaArchives {
    static void sync(Path root, Path mods) throws IOException {
        Path previous = mods.resolveSibling("archive-packages");
        try (DirectoryStream<Path> links = Files.newDirectoryStream(mods, "archive-*")) {
            for (Path link : links) {
                if (Files.isSymbolicLink(link)) {
                    Path target = Files.readSymbolicLink(link);
                    if (target.startsWith(previous) || root.equals(target.getParent())) {
                        Files.delete(link);
                    }
                }
            }
        }
        try (DirectoryStream<Path> sources = Files.newDirectoryStream(root)) {
            for (Path source : sources) {
                String name = source.getFileName().toString();
                String suffix = name.substring(name.lastIndexOf('.') + 1).toLowerCase(Locale.ROOT);
                if (name.indexOf('.') < 0 || !(suffix.equals("bmod") || suffix.equals("bpack"))
                        || !Files.isRegularFile(source, NOFOLLOW_LINKS)) {
                    continue;
                }
                UUID id = UUID.nameUUIDFromBytes(name.getBytes(StandardCharsets.UTF_8));
                Path link = mods.resolve("archive-" + id + "." + suffix);
                if (Files.notExists(link, NOFOLLOW_LINKS)) {
                    Files.createSymbolicLink(link, source);
                }
            }
        }
    }
}
