-- Claw. How these files work: games/README.md in the source code.
include("levels")

return {
    api = 1,
    name = "Claw",
    wwdGame = 1,

    -- Maps of this game have LEVEL<number> in their tiles path.
    levelPrefix = "LEVEL",
    levels = 14,

    archive = "CLAW.REZ",
    executable = "CLAW.EXE",
    packages = {
        { source = "GAME", mount = "GAME" },
        { source = "CLAW", mount = "CLAW" },
        { source = "LEVEL%d", mount = "LEVEL" },
    },
    transparent = { index = 0 },
    startMarker = { imageSet = "CLAW", frame = 13, z = 4000 },

    logics = include("logics"),
    types = include("types"),
    toolbar = include("toolbar"),
    toolbarItems = include("toolbarItems"),
    items = include("items"),
    editors = include("editors"),

    -- CrazyHook's parameters; the original game has none.
    launch = function(map, options)
        if not options.crazyHook then return "" end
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
        return table.concat(arguments, " ")
    end,
}
