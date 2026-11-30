# Blackout Cinematics

Place replacement MP4s in `assets/videos/` before building. Match the original XMV basename, for example `02_n.mp4` for `D:\videos\02_n.xmv`. The build includes the local movies in the importable archive. Game footage stays outside the source repository.

On the US executable, the mod intercepts the XMV file-open, frame, rewind and release operations. A missing file or failed initial decode delegates to the original game. Blackout Decoders reads the replacement on the host and supplies its frame timestamps. The native D3D12 renderer samples the replacement at its decoded dimensions, including when the game draws a movie through the menu aperture. The game keeps its original logical 640×480 surfaces and controls playback, skipping and looping. The supplied clips and their US XMV originals have no embedded audio tracks.
