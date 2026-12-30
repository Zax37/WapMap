-- Gruntz.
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

    mapFields = { "name", "author", "date", "tilesPath", "compression" },
    planeFields = { "planes", "name", "tileSet", "size", "movement", "z", "wrap" }, -- tiles are always 32 x 32

    logics = include("logics"),
    types = include("types"),
    -- A trigger lists the switches that work it, up to the first zero.
    links = {
        {
            id = "switches", label = "EditObj_Gruntz.Switches", from = { "trigger", "secretTrigger", "checkpoint" },
            to = { "switch" }, fields = include("path").rects, reversed = true, color = 0xAAFFC000,
        },
    },
    toolbar = {
        { "grunt", "creationPoint" }, { "pickup", "covered", "giantRock" },
        { "switch", "trigger", "secretTrigger", "checkpoint" }, { "teleporter", "secretTeleporter" },
        { "rollingBall", "hazard", "cloud" }, { "text", "brick", "decoration" }, { "flag", "exit" },
    },
    toolbarItems = include("toolbarItems"),
    editors = include("editors"),
}
