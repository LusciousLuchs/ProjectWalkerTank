// Project Walker - the workshop's Hull tab: shape the hull like in Sprocket (see core/hull.hpp).
// Pick corners or plates in the 3D view and drag the coloured arrows (red across, green up, blue along, amber out of a
// plate); push the front or back plate out into a new section, cut rings and edges in, set each plate's thickness, and
// place the weapons' hardpoints on the hull. Mirroring keeps both sides the same. Ctrl+Z / Ctrl+Y undo and redo.
#pragma once
#include "mech.hpp"

namespace hulledit {
bool active();                      // the Hull tab is open (the walker stands still in the workshop)
bool plateView();                   // the plates coloured by thickness
void beginFrame();                  // (the workshop, every frame) before the panels
void endFrame();
void panel(MechDesign& d);          // the tab's controls (marks it active this frame)
bool input(MechDesign& d, bool overUi);   // the mouse and keys in the 3D view; true: it used the mouse
void overlay(const MechDesign& d);  // edges, corners, picks and arrows over the 3D view
void demo(MechDesign& d, int what); // (screenshots) 0 a shaped hull with its front plate picked, 1 the plates' thickness, 2 corners, 3 weapons
}
