/* [TAIZO] T102 — the same 30 frames per second in every area.
 *
 * The main loop (0x80022894) ends each frame of the exploration with VSync(2): 30 frames per second. In two places the
 * game waits for three refreshes instead, 20 frames per second, because the PlayStation could not keep up with what is
 * drawn there: map 8, where the view ripples, and map 0x0B until event flag 0x11 is set. Here there is time to spare,
 * and frame generation (T021) counts on 30. Everything there then moves at the pace it has in the other areas. */
#include <stdint.h>

#include "cpu_state.h"
#include "func_override.h"

#define VSYNC        0x800B663Cu   /* (refreshes since the last call) */
#define SLOW_AREA_RA 0x80022968u   /* after the one call that asks for 3 */

static int on_vsync(CPUState *cpu) {
    if (cpu->gpr[31] == SLOW_AREA_RA && cpu->gpr[4] == 3) cpu->gpr[4] = 2;
    return 0;   /* the game's own routine goes on */
}

__attribute__((constructor)) static void taizo_fps_register(void) {
    func_override_add("taizo.fps.vsync", VSYNC, on_vsync, 0);
}
