"""Check deterministic fixed-step pacing without loading the game or the GPU."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os, subprocess, shlex
root=Path(__file__).resolve().parents[1]
patch=(root/'runtime/hle/fusion_patches.c').read_text()
vk=(root/'runtime/nvn/vulkan/device.c').read_text()
def grab(s,start,end):
    i=s.index(start)
    return s[i:s.index(end,i)]
code=r'''
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#define LOG(...) ((void)0)
static int env_off(const char *s) {return 0;}
static uint64_t now = 1000000000;
static uint64_t plat_now_ns(void) {return now;}
''' + grab(patch,'#define TICK_NS','// Debug: LARECOMP_DEBUG_RENDER_FPS') + r'''
static int replays(double hz) {
    static double extra_phase;
    int allowed = (int)ceil(hz/60.0)-1;
    double ip_hz;
''' + grab(vk,'        ip_hz = fmin(hz, 60.0','    } else ip_hz = hz *') + r'''
    return allowed;
}
int main(void) {
    for(int rate=30;rate<=60;rate++){
        uint64_t start=now+2000000000;
        int updates=0;
        for(int i=0;i<rate*60;i++){
            now=start+(uint64_t)i*1000000000/rate;
            int count=0;
            do {++count;assert(count<=4);} while (!(fusion_frame_draw(0,2)&2));
            updates+=count;
        }
        assert(abs(updates-3600)<=2);
    }
    puts("PASS 31 presentation rates, 30 to 60 Hz, 60 seconds each, within two updates of 3600");
    for(int hz=61;hz<=360;hz++){
        int displayed=0;
        for(int j=0;j<3600;j++) displayed+=1+replays(hz);
        assert(abs(displayed-hz*60)<=1);
    }
    puts("PASS 300 display rates, 61 to 360 Hz, fractional replay count within one presentation per minute");
}
'''
with TemporaryDirectory() as tmp:
    src=Path(tmp)/'check.c'
    src.write_text(code)
    exe=src.with_suffix('.exe' if os.name=='nt' else '')
    subprocess.run(shlex.split(os.environ.get('CC','clang'))+['-std=gnu11',str(src),'-lm','-o',str(exe)],check=True)
    env=dict(os.environ)
    env.pop('LARECOMP_FRAME_SKIP',None)
    subprocess.run([str(exe)],check=True,env=env,timeout=10)