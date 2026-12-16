Dark landmark restyle, 16 December 2026.

space_needle.png and kingdome.png are the active indexed reference_city landmark0/1 art, using the office-building palette and original dimensions/pivots. ferry.png previews src/title.c draw_ferry. Prior art is archived under source/archive/title_landmarks_before_dark.

Offline authored geometry is retained in tools/title_landmark_art.h; tools/render_title_landmarks.c captures the native drawing routines. Needle is fitted with nearest-neighbour to its existing 41x110 registered frame. No additional runtime textures or models are loaded.
