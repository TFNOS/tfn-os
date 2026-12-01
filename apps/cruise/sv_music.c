// SUNSET VIEW: the MIDI pieces of other games, as copies in the CRUISE object (sunset_view.inc, SV_TUNES).
// Each music file has one owner app (main/apps.json), and an app folder includes no file of another app folder.
// So sv_tunes/ has copies of the music files of those games (the files of the games with one line on top;
// only KEEPER is in this tree), and this file includes them with their global names changed to SV_* (the host tests
// link all apps into one program).
#define KEEPER_TRACKS       SV_KEEPER_TRACKS
#define KEEPER_TRACK_COUNT  SV_KEEPER_TRACK_COUNT
#define QUEST_TRACKS        SV_QUEST_TRACKS
#define QUEST_TRACK_COUNT   SV_QUEST_TRACK_COUNT
#define SCENES_TRACKS       SV_SCENES_TRACKS
#define SCENES_TRACK_COUNT  SV_SCENES_TRACK_COUNT
#define SCENES_SECS         SV_SCENES_SECS
#define FRAME_TRACKS        SV_FRAME_TRACKS
#define FRAME_TRACK_COUNT   SV_FRAME_TRACK_COUNT
#define TM_TRACKS           SV_TM_TRACKS
#define TM_TRACK_COUNT      SV_TM_TRACK_COUNT
#define tm_music_resume     sv_tm_music_resume

#include "sv_tunes/keeper_music.inc"
#undef BG_TRACK_Z
#include "sv_tunes/quest_music.inc"
#undef BG_TRACK_Z
#include "sv_tunes/scenes_music.inc"
#undef BG_TRACK_Z
#include "sv_tunes/frame_music.inc"
#undef BG_TRACK_Z
#include "sv_tunes/tm_music.inc"
