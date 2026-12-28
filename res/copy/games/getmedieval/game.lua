-- Get Medieval. Only what's needed to open maps; types, toolbar and editors can be added like in claw/.
return {
    api = 1,
    name = "Get Medieval",
    wwdGame = 2,

    levelPrefix = "DUNGEON",
    levels = 8,
    levelName = "{NewMap.Area} %d",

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
}
