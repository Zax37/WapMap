-- Get Medieval. The windows and buttons only cover the most important objects so far; more can be added like in claw/.
return {
    api = 1,
    name = "Get Medieval",
    wwdGame = 2,

    levelPrefix = "DUNGEON",
    levels = 8,
    levelName = "{NewMap.Area} %d",
    newMap = { tilesPath = "\\DUNGEON%d\\TILES" },

    brushPrefix = "m",
    brushConstant = "wmGETMEDIEVAL",

    archive = "MEDIEVAL.REZ",
    executable = "MEDIEVAL.EXE",
    packages = {
        { source = "GAME", mount = "GAME" },
        { source = "ENEMIES", mount = "ENEMIES" },
        { source = "PLAYERS", mount = "PLAYERS" },
        { source = "DUNGEON%d", mount = "DUNGEON" },
    },
    transparent = { color = 0xFF0084 },
    startMarker = { imageSet = "GAME_CONFIGCONTROLS", frame = 3 },

    mapFields = { "name", "author", "date", "tilesPath", "compression" },
    planeFields = { "planes", "name", "tileSet", "size", "movement", "z", "wrap" }, -- tiles are always 32 x 32

    logics = include("logics"),
    types = include("types"),
    links = {
        {
            id = "door", label = "EditObj_GetMedieval.Door", from = { "doorTrigger" }, to = { "door" }, fields = { "smarts" },
            color = 0xAAFFC000,
        },
        {
            id = "bossDoor", label = "EditObj_GetMedieval.Door", from = { "boss" }, to = { "door" }, fields = { "powerup" },
            color = 0xAAFFC000,
        },
    },
    toolbar = {
        { "item", "chest" }, { "enemy", "spawner", "curse" }, { "stunPlate", "tarPit", "lavaPit" },
        { "door", "doorTrigger", "teleporter", "exit" },
    },
    toolbarItems = include("toolbarItems"),
    editors = include("editors"),
}
