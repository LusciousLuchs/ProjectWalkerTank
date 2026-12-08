// Project Walker - the interface's sounds: a soft high blip when the mouse comes onto a button, a rising two-tone
// chirp when one is pressed, a deeper confirm for the big orders (deploy). Synthesised at start, no sound files.
#pragma once

namespace uisound {
void init();          // after the window opens (does nothing without an audio device)
void frame();         // after the interface's widgets each frame: plays hover and click sounds
void confirm();       // the big orders: deploy, into battle
void shutdown();
}
