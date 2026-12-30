-- Gruntz. The windows and buttons only cover a few kinds of objects so far; more can be added like in claw/.
return {
    api = 1,
    name = "Gruntz",
    wwdGame = 3,

    levelPrefix = "AREA",
    levels = 8,
    levelName = "NewMap.Gruntz_%d",
    newMap = { tilesPath = "\\AREA%d\\TILEZ" },

    brushPrefix = "g",
    brushConstant = "wmGRUNTZ",

    archive = "GRUNTZ.REZ",
    executable = "GRUNTZ.EXE",
    packages = {
        { source = "GAME", mount = "GAME" },
        { source = "GRUNTZ", mount = "GRUNTZ" },
        { source = "AREA%d", mount = "LEVEL" },
    },
    folders = { images = "IMAGEZ", sounds = "SOUNDZ", anims = "ANIZ", tiles = "TILEZ", logics = "LOGICZ" },
    defaultDirection = "SOUTH", -- animations are shared by all directions of an object
    transparent = { color = 0xFF0084 },
    teamColors = { folder = "GRUNTZ/PALETTEZ", from = { "TOOL", "TOY" } },
    startMarker = { imageSet = "GAME_GRUNTSELECTEDSPRITE" },

    logics = include("logics"),
    types = include("types"),
    toolbar = {
        { "grunt", "creationPoint" }, { "pickup", "covered", "giantRock" }, { "teleporter", "rollingBall" },
        { "flag", "exit" },
    },
    toolbarItems = include("toolbarItems"),
    editors = include("editors"),
}
