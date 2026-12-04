"""Synthetic SDL/CLI regression: still captures must not depend on render speed."""
import json
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parent.parent
COMMON = ["core.c", "npcvm.c", "ro_jobs.c", "assets.c", "atlas.c", "soft_gfx.c", "render.c", "ui.c", "audio.c"]


def run(argv, **kwargs):
    print("COMMAND " + json.dumps([str(a) for a in argv]), flush=True)
    return subprocess.run([str(a) for a in argv], check=True, cwd=ROOT, **kwargs)


class ShotTransition(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        (ROOT / "build").mkdir(exist_ok=True)
        cls.tmp = tempfile.TemporaryDirectory(prefix="shot-test-", dir=ROOT / "build")
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.work = Path(cls.tmp.name)
        cls.assets = cls.work / "assets"
        run(["python3", ROOT / "tools/gen_host_fixtures.py", cls.assets])
        cls.font = os.environ.get("FONT")
        if not cls.font:
            cls.font = subprocess.run(["fc-match", "-f", "%{file}", "Liberation Sans"],
                                      check=True, capture_output=True, text=True).stdout
        if not Path(cls.font).is_file():
            raise RuntimeError("Set FONT to an installed TTF for the screenshot regression")
        flags = subprocess.run(["pkg-config", "--cflags", "--libs", "sdl2", "SDL2_ttf", "SDL2_mixer"],
                               check=True, capture_output=True, text=True).stdout
        cls.flags = shlex.split(flags)
        cls.cc = os.environ.get("CC", "gcc")
        cls.env = {**os.environ, "SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}
        cls.binaries = {}
        for label, code in [("frozen", "return 0;"), ("elapsed", "static Uint64 tick; tick+=1000; return tick;")]:
            clock = cls.work / (label + ".c")
            clock.write_text("#include <SDL.h>\nUint64 __wrap_SDL_GetTicks64(void) { " + code + " }\n")
            binary = cls.work / label
            cls.compile(binary, [ROOT / "engine/main.c", ROOT / "engine/net.c", clock])
            cls.binaries[label] = binary

    @classmethod
    def compile(cls, binary, extra):
        run([cls.cc, "-std=c99", "-D_DEFAULT_SOURCE", "-O1", "-g", "-Wall", "-Wextra", "-Werror",
             "-Iengine", *[ROOT / "engine" / n for n in COMMON], *extra, *cls.flags,
             "-Wl,--wrap=SDL_GetTicks64", "-lm", "-o", binary])

    def test_cli_capture_matches_elapsed_frame_even_with_frozen_clock(self):
        frames = []
        for label, binary in self.binaries.items():
            frame = self.work / (label + ".ppm")
            run([binary, "--new", "--slot", "0", "--map", self.assets / "maps/town.rmap",
                 "--assets", self.assets, "--font", self.font, "--save-path", self.work / (label + ".dat"),
                 "--shot", frame, "--shot-ticks", "0"], env=self.env)
            data = frame.read_bytes()
            self.assertTrue(data.startswith(b"P6\n640 480\n255\n"))
            pixels = data.split(b"\n255\n", 1)[1]
            self.assertEqual(len(pixels), 640 * 480 * 3)
            self.assertTrue(any(pixels), "fixture scene must be visible")
            frames.append(pixels)
        self.assertEqual(frames[0], frames[1], "--shot captured an unfinished map fade")

    def test_normal_frame_keeps_its_fade_until_explicitly_finished(self):
        source = self.work / "normal-frame.c"
        source.write_text('''#include "render.h"
#include <SDL.h>
int main(int argc, char **argv) {
 if(argc!=4 || SDL_Init(SDL_INIT_VIDEO)!=0) return 2;
 RoWorld w; if(!ro_world_new(&w,argv[1])) return 3;
 RoRenderer *r=ro_render_alloc(); if(!r || !ro_render_init(r,argv[2],argv[3],argv[1])) return 4;
 ro_render_frame(r,&w); const uint16_t *p=ro_render_pixels(r); int lit_before=0,lit_after=0;
 for(int i=0;i<RO_SCREEN_W*RO_SCREEN_H;i++) lit_before+=p[i]!=0;
 ro_render_finish_transition(r); ro_render_frame(r,&w); p=ro_render_pixels(r);
 for(int i=0;i<RO_SCREEN_W*RO_SCREEN_H;i++) lit_after+=p[i]!=0;
 ro_render_free(r); ro_world_free(&w); SDL_Quit();
 return lit_before==0 && lit_after>0 ? 0 : 5;
}
''')
        binary = self.work / "normal-frame"
        self.compile(binary, [source, self.work / "frozen.c"])
        run([binary, self.assets / "maps/town.rmap", self.font, self.assets], env=self.env)


if __name__ == "__main__":
    unittest.main()
