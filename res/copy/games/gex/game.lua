-- Gex, as maps in the common format (*.map.json). Kinds of objects, their pictures and what they usually are in a level are
-- read from the files next to the map, see assets.lua.
local assets = include("assets")
local objects = include("objects")

return {
    api = 1,
    name = "Gex",
    offered = false, -- maps are recognized by the game named in them, and there's nothing to install
    transparent = { index = 0 },
    startLogic = objects.markType,
    mapFields = { "name", "author" },
    planeFields = { "size" }, -- one layer with the tiles of the level
    icons = { "../../icon/ICON.ico", "../icon/ICON.ico", "ICON.ico" },
    isStart = objects.isStart,
    isEnd = objects.isEnd,
    objectName = function(obj, _, kind) return objects.name(obj, assets.usual[obj.logic], assets.values, kind) end,

    -- The type of an object is a number, which tells its pictures and script; "value" tells what it does.
    properties = {
        { name = "value", field = "smarts", optional = true },
        { name = "flags", field = "userFlags", optional = true, mirror = 32768, invert = 16384, layer = 256, layers = 16 },
        { name = "registers", fields = objects.registerFields, numbers = objects.registers },
        { name = "with", fields = { "user1", "user2", "user3", "user4", "user5", "user6", "user7", "user8" }, reference = true },
        { name = "text", field = "name", text = true },
    },
    -- Objects that come together with this one.
    links = {
        {
            id = "with", label = "EditObj_Gex.With", color = 0xFFFFC000, keepPlaces = true,
            fields = { "user1", "user2", "user3", "user4", "user5", "user6", "user7", "user8" },
        },
    },
    collisions = include("collisions"),
    assets = assets.list,

    types = include("types")(assets, objects),
    toolbar = { { "fly", "power" }, { "door", "checkpoint", "television" }, { "platform" }, { "other" } },
    toolbarItems = include("toolbarItems")(assets, objects),
    editors = include("editors")(assets, objects),
}
