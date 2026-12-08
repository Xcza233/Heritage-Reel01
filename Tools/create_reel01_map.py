# 生成独立的玄关教学地图 /Game/Reel01/Maps/L_Reel01_Foyer（空关卡，场景由 AReelGameMode 运行时生成）
import unreal
assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)

MAP_DIR = "/Game/Reel01/Maps"
MAP_NAME = "L_Reel01_Foyer"
MAP_PATH = MAP_DIR + "/" + MAP_NAME

if assets.does_asset_exist(MAP_PATH):
    unreal.log("[Reel01] map already exists: " + MAP_PATH)
    world = assets.load_asset(MAP_PATH)
else:
    factory = unreal.WorldFactory()
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    world = tools.create_asset(MAP_NAME, MAP_DIR, unreal.World, factory)
    unreal.log("[Reel01] created map: " + str(world))

gm_class = unreal.load_class(None, "/Script/HeritageGame.ReelGameMode")
unreal.log("[Reel01] game mode class: " + str(gm_class))

settings = world.get_world_settings()
settings.set_editor_property("default_game_mode", gm_class)
unreal.log("[Reel01] world settings game mode set")

ok = assets.save_asset(MAP_PATH, only_if_is_dirty=False)
unreal.log("[Reel01] saved: " + str(ok))
