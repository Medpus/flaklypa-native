#include "engine/game.h"

#include "activities/activity.h"
#include "activities/bouquet.h"
#include "activities/chess.h"
#include "activities/colorfill.h"
#include "activities/draughts.h"
#include "activities/fence.h"
#include "activities/gallery.h"
#include "activities/info.h"
#include "activities/jigsaw.h"
#include "activities/mahjong.h"
#include "activities/movieplayer.h"
#include "activities/puzzle.h"
#include "activities/sliding.h"
#include "engine/macros.h"
#include "extras/anaglyph.h"
#include "extras/gametrivia.h"
#include "extras/mathlab.h"
#include "extras/synonym.h"
#include "games/audiopairs.h"
#include "games/balloonhunt.h"
#include "games/beemaze.h"
#include "games/bugzzz.h"
#include "games/buildabike.h"
#include "games/buttercol.h"
#include "games/butterfly.h"
#include "games/hopscotch.h"
#include "games/hustle.h"
#include "games/lettersort.h"
#include "games/mountain.h"
#include "games/pipeline.h"
#include "games/sockdrawer.h"
#include "games/textinvader.h"
#include "games/whackamole.h"
#include "games/wheelbarrow.h"
#include "menus/birthday.h"
#include "menus/credits.h"
#include "menus/goodbye.h"
#include "menus/intro.h"
#include "menus/logo.h"
#include "menus/mainscore.h"
#include "menus/menu.h"
#include "menus/outro.h"
#include "menus/sceneindex.h"
#include "menus/tournament.h"
#include "menus/tourneyscore.h"
#include "racing/race.h"
#include "racing/racemenu.h"
#include "rooms/buildacar.h"
#include "rooms/desk.h"
#include "rooms/garage.h"
#include "rooms/house.h"
#include "rooms/intent.h"
#include "rooms/morning.h"
#include "rooms/outtent.h"
#include "rooms/pee.h"
#include "rooms/town.h"
#include "rooms/tvroom.h"
#include "rooms/tvstation.h"
#include "rooms/yard.h"

Scene *GAME_scenes[] = {
    &LOGO_scene,
    &BIRTHDAY_scene,
    &MENU_scene,
    &SCENEINDEX_scene,
    &MAINSCORE_scene,
    &CREDITS_scene,
    &TOURNEYSCORE_scene,
    &TOURNAMENT_scene,
    &INTRO_scene,
    &YARD_scene,
    &DESK_scene,
    &PEE_scene,
    &HOUSE_scene,
    &TVROOM_scene,
    &GARAGE_scene,
    &MORNING_scene,
    &TOWN_scene,
    &OUTTENT_scene,
    &INTENT_scene,
    &BUILDACAR_scene,
    &TVSTATION_scene,
    &RACE_scene,
    &GOODBYE_scene,
    &OUTRO_scene,
    &RACEMENU_scene,
    &LETTERSORT_scene,
    &BUGZZZ_scene,
    &SOCKDRAWER_scene,
    &WHEELBARROW_scene,
    &AUDIOPAIRS_scene,
    &HOPSCOTCH_scene,
    &BEEMAZE_scene,
    &BUILDABIKE_scene,
    &MOUNTAIN_scene,
    &PIPELINE_scene,
    &BUTTERFLY_scene,
    &BUTTERCOL_scene,
    &HUSTLE_scene,
    &TEXTINVADER_scene,
    &BALLOONHUNT_scene,
    &WHACKAMOLE_scene,
    &GALLERY_scene,
    &BOUQUET_scene,
    &FENCE_scene,
    &JIGSAW_scene,
    &DRAUGHTS_scene,
    &SLIDING_scene,
    &CHESS_scene,
    &MOVIEPLAYER_scene,
    &INFO_scene,
    &ACTIVITY_scene,
    &COLORFILL_scene,
    &MAHJONG_scene,
    &PUZZLE_scene,
    &ANAGLYPH_scene,
    &GAMETRIVIA_scene,
    &MATHLAB_scene,
    &SYNONYM_scene,
};

int GAME_sceneCount = LENGTH(GAME_scenes);
