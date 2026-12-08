// Project Walker - where the player's own files live. Like PolyGun: Documents/OAB Foundry/Project Walker, with the
// saved mech designs in its Designs folder. Installing, updating or uninstalling the game never touches it. If
// Documents can't be found or written to, everything stays next to the game as before.
#pragma once
#include <string>

std::string documentsFolder();   // the player's Documents folder ("" if unknown)
void initAppFolder();            // call once at start: makes the folders, carries over designs from older versions
std::string appFolder();         // Documents/OAB Foundry/Project Walker ("" = the game's own folder)
std::string designsFolder();     // where mech designs are saved
std::string campaignsFolder();   // where campaign saves go (one per faction)
void openFolder(const std::string& dir);   // show a folder in Explorer / the file manager
