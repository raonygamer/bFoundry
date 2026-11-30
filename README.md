# Blackout Cinematics

Place replacement MP4s in `assets/videos/` before building. Match the original XMV basename, for example `02_n.mp4` for `D:\videos\02_n.xmv`. The build includes the local movies in the importable archive. Game footage stays outside the source repository.

On the US executable, the native XMV player owns the file, decoder handle, packet callbacks, timestamps, skip, rewind and release. Cinematics observes successful native frame presentations and supplies replacement pixels at the MP4 resolution. Intermediate MP4 frames are presented within the native frame interval. Missing media and replacement decoding failures leave the original game surface available. The menu aperture and other movie placements still use the original geometry. The supplied clips and their US XMV originals have no embedded audio tracks.
