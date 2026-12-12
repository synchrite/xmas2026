// Stand-ins for two optional dependencies of spessasynth_core that are only needed for compressed
// (SF3 / Ogg Vorbis, zlib) sound banks.  The page uses a plain .sf2, so they are never called.
export const StbVorbis = { ready: Promise.resolve(), decode() { throw new Error("compressed sound banks are not supported here"); } };
export function inflateSync() { throw new Error("compressed sound banks are not supported here"); }
