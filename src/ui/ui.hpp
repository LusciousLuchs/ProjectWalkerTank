#pragma once
void uiSetup();
void uiFrame();   // every screen's panels and the battle HUD, called between rlImGuiBegin/End
void uiOpenSettings();   // show the Settings window (over the main menu)
void uiOpenTab(int tab);   // (screenshots) the workshop opens on this tab: 0 Chassis, 1 Hull, 2 Arms, ...
