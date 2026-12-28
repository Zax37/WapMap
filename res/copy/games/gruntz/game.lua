-- Gruntz. Only what's needed to open maps; types, toolbar and editors can be added like in claw/.
return {
    api = 1,
    name = "Gruntz",
    wwdGame = 3,

    levelPrefix = "AREA",
    levels = 8,
    levelName = "NewMap.Gruntz_%d",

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
    startMarker = { imageSet = "GAME_GRUNTSELECTEDSPRITE" },
}
