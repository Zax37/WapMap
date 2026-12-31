-- Claw. How these files work: games/README.md in the source code.
include("levels")

return {
    api = 1,
    name = "Claw",
    wwdGame = 1,

    -- Maps of this game have LEVEL<number> in their tiles path.
    levelPrefix = "LEVEL",
    levels = 14,
    levelName = "NewMap.Claw_%d",
    newMap = { file = "templates/level%d.wwd", extraPlanes = true },

    archive = "CLAW.REZ",
    executable = "CLAW.EXE",
    packages = {
        { source = "GAME", mount = "GAME" },
        { source = "CLAW", mount = "CLAW" },
        { source = "LEVEL%d", mount = "LEVEL", describesAssets = true },
        -- Claw 2: "LEVEL5_OFFICER" is from level 5, whatever the base level is.
        { source = "LEVEL%d", mount = "LEVEL%d", otherLevels = true },
    },
    -- Claw 2: what a *.map.json has of its own. Claw's look is the player's choice.
    mapBundles = { withoutImages = { "CLAW" } },
    transparent = { index = 0 },
    startMarker = { imageSet = "CLAW", frame = 13, z = 4000 },

    brushPrefix = "c",
    -- Brushes of WapMap 0.6.0. An update leaves them next to brushes/level1.lua and the others that took their place.
    oldBrushes = {
        "c1column", "c1door", "c1ladder", "c1platform", "c1spikes", "c1wall", "c2armata", "c2battlements", "c2cloud",
        "c2door", "c2ladder", "c2mud", "c2platform", "c2room", "c2tower", "c2window", "c2woodlog", "c2woodlogdouble",
        "c3bushy", "c3ground", "c3ladder", "c3spikesdark", "c3spikeslight", "c3tree", "c3treeleafs", "c4bridge", "c4ladder",
        "c4land", "c4tree", "c4treeland", "c7ladder", "c8ladder", "c10ladder", "c11ladder", "c11wallbck", "c13klody",
        "c14ladder",
    },
    brushConstant = "wmCLAW",

    -- The game takes the palette of the level by itself, and only WapWorld used the paths of the archive and the executable.
    mapFields = { "name", "author", "date", "tilesPath", "compression", "useZ" },

    -- With the score for each.
    treasures = {
        { imageSet = "COINS", label = "Stats.Lab_Treasure1", value = 100 },
        { imageSet = "GOLDBARS", label = "Stats.Lab_Treasure2", value = 500 },
        { imageSet = "RINGS", label = "Stats.Lab_Treasure3", value = 1500 },
        { imageSet = "CHALICES", label = "Stats.Lab_Treasure4", value = 2500 },
        { imageSet = "NECKLACE", label = "Stats.Lab_Treasure5", value = 2500 },
        { imageSet = "CROSSES", label = "Stats.Lab_Treasure6", value = 5000 },
        { imageSet = "SCEPTERS", label = "Stats.Lab_Treasure7", value = 7500 },
        { imageSet = "GECKOS", label = "Stats.Lab_Treasure8", value = 10000 },
        { imageSet = "CROWNS", label = "Stats.Lab_Treasure9", value = 15000 },
        { imageSet = "JEWELEDSKULL", label = "Stats.Lab_Treasure10", value = 25000 },
    },

    logics = include("logics"),
    types = include("types"),
    toolbar = include("toolbar"),
    toolbarItems = include("toolbarItems"),
    items = include("items"),
    editors = include("editors"),

    movedArea = function(obj)
        if obj.logic == "SlidingElevator" then return end
        if obj.logic:find("Elevator", 1, true) then return "always" end
        return "ask", obj.logic == "Shake" and "attackRect"
    end,

    -- Kept by the installer of the RealNetworks version.
    installKeys = {
        { key = "SOFTWARE\\Classes\\Software\\RealNetworks\\Games", prefix = "Claw", subkey = "1.0", value = "InstallPath" },
    },

    -- CrazyHook's parameters; the original game has none.
    launch = {
        version = { 1, 4 },
        section = "CrazyHook",
        title = "Options.CrazyHook",
        missing = "Options.CrazyHookNotFound",
        fromPosition = true,
        options = {
            { kind = "resolution", id = "resolution", key = "Display", label = "Options.GameRes" },
            { kind = "checkbox", id = "debugInfo", key = "DebugInfo", label = "Options.DebugInf" },
            { kind = "checkbox", id = "godMode", key = "GodMode", label = "Options.GodMode" },
            { kind = "checkbox", id = "armor", key = "ArmorMode", label = "Options.ArmorMode" },
        },
        arguments = function(map, options)
            local arguments = { 'CL:"' .. map .. '"' }
            local function add(argument) arguments[#arguments + 1] = argument end
            if options.width and options.height then
                add(string.format('RES:"%dx%d"', options.width, options.height))
            end
            if options.x and options.y then
                add(string.format('POS:"%dx%d"', options.x, options.y))
                add("-NOALIGN")
            end
            if options.debugInfo then add("-DEBUGINFOS") end
            if options.godMode then add("-GOD") end
            if options.armor then add("-ARMOR") end
            return arguments
        end,
    },
}
