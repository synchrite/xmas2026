/* Browser build of the Munt MT-32 emulator (libmt32emu, LGPL 2.1 or later) for the tune test
 * page.  The emulator needs the MT-32's two ROM files, which are Roland's and are not part of
 * this project: the page asks the visitor for their own copies and passes them in here.
 */
#include <stdlib.h>
#include <string.h>
#include "mt32emu.h"

#define EXPORT(n) __attribute__((export_name(#n)))
using namespace MT32Emu;

static Synth *synth;
static SampleRateConverter *src;
static const ROMImage *rom[2];
static ArrayFile *file[2];
static float out[2 * 4096];

extern "C" {
EXPORT(m_alloc) void *m_alloc(int n) { return malloc((size_t)n); }
/* which: 0 the control ROM (64 KB), 1 the PCM ROM (512 KB).  Returns 1 if the emulator knows the file. */
EXPORT(m_rom) int m_rom(int which, const unsigned char *data, int len)
{
    if (rom[which]) { ROMImage::freeROMImage(rom[which]); delete file[which]; rom[which] = 0; }
    file[which] = new ArrayFile(data, (size_t)len);
    rom[which] = ROMImage::makeROMImage(file[which]);
    if (!rom[which] || !rom[which]->getROMInfo() ||
        rom[which]->getROMInfo()->type != (which ? ROMInfo::PCM : ROMInfo::Control)) return 0;
    return 1;
}
EXPORT(m_open) int m_open(int rate)
{
    if (!rom[0] || !rom[1]) return 0;
    if (src) { delete src; src = 0; }
    if (synth) { synth->close(); delete synth; }
    synth = new Synth();
    if (!synth->open(*rom[0], *rom[1])) return 0;
    src = new SampleRateConverter(*synth, (double)rate, SamplerateConversionQuality_GOOD);
    return 1;
}
EXPORT(m_msg) void m_msg(const unsigned char *d, int len)
{
    if (!synth) return;
    if (d[0] == 0xF0) synth->playSysexNow(d, (Bit32u)len);
    else synth->playMsgNow((Bit32u)d[0] | ((Bit32u)(len > 1 ? d[1] : 0) << 8) | ((Bit32u)(len > 2 ? d[2] : 0) << 16));
}
EXPORT(m_render) float *m_render(int frames)
{
    if (frames > 4096) frames = 4096;
    if (src) src->getOutputSamples(out, (unsigned)frames); else memset(out, 0, sizeof out);
    return out;
}
}
