#ifndef TOWN_TOWNMENU_PLATFORM_H
#define TOWN_TOWNMENU_PLATFORM_H

class Sound2D;

// Engine-facing operations used by VisitTown. Native tests provide link-time
// replacements, leaving the VisitTown control flow identical to production.
void TownMenuSetStreamingInterval(unsigned int interval);
void TownMenuStopSailingSounds();
void TownMenuStartTownSounds(bool keepMusic);
void TownMenuStopTownSounds(bool keepMusic);
void TownMenuStartSailingSounds();
void TownMenuPlayTownMusic(int music);
void TownMenuPlayArrivalMusic();
void TownMenuPlayReturnMusic();
void TownMenuPostTownAmbiencePlay(int group);
void TownMenuPostTownAmbienceStop(float fadeTime);
void TownMenuRenderFrame(float flashDuration);
void TownMenuFadeIntoScene(int disabledOptions, int cityIndex);
void TownMenuFadeOutScene();
int TownMenuDetachLandscape();
void TownMenuRestoreLandscape(int waterDetail);
void TownMenuRunStatusMenu();
void TownMenuReleaseSound(Sound2D** handle);

#endif
