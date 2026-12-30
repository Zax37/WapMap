-- The Adventures of Lomax, as maps in the common format (*.map.json). Kinds of objects and all pictures are read from the
-- files next to the map, see assets.lua.
local assets = include("assets")
local levels = include("levels")

local function has(list, name)
    for _, entry in ipairs(list) do
        if entry == name then return true end
    end
    return false
end

return {
    api = 1,
    name = "Lomax",
    offered = false, -- maps are recognized by the game named in them, and there's nothing to install
    transparent = { index = 0 },
    startLogic = "Start",
    mapFields = { "author" }, -- levels are recognized by the name of the map
    planeFields = { "size" }, -- one layer with tiles of the world, and rooms that repeat do it by themselves
    icons = { "../../icon/ICON.ico", "../icon/ICON.ico", "ICON.ico" },

    properties = {
        { name = "flags", field = "smarts" },
        { name = "params", fields = { "user1", "user2", "user3", "user4", "user5", "user6", "user7", "user8" } },
        { name = "link", field = "powerup", reference = true, flagProperty = "flags", flag = 32768 },
    },
    collisions = include("collisions"),
    -- The object that this one brings to life, or that belongs to it.
    links = { { id = "link", label = "EditObj_Lomax.Link", fields = { "powerup" }, color = 0xFFFFC000 } },

    assets = assets.list,

    scene = include("scene"),

    -- Rooms only have numbers, so the list tells what they are by their size, doors and place in the game.
    roomName = function(room)
        local text = room.name .. "  (" .. room.width .. " x " .. room.height .. ")"
        local place = levels.find(room.map, room.number)
        if place then
            if levels.isPlayed(place) then
                text = text .. "  {EditObj_Lomax.Level} " .. place.level .. "." .. place.part
                if place.index > 1 then text = text .. "  {EditObj_Lomax.Behind} " .. place.rooms[place.index - 1] end
            else
                text = text .. "  {EditObj_Lomax.Background}"
            end
        end
        if has(room.logics, "Start") then text = text .. "  {EditObj_Lomax.Start}" end
        if has(room.logics, "Exit") then text = text .. "  {EditObj_Lomax.Exit}" end
        if has(room.logics, "Finish") then text = text .. "  {EditObj_Lomax.Finish}" end
        return text
    end,

    roomLayers = function(room)
        local place = levels.find(room.map, room.number)
        local result = {}
        for index, number in ipairs(place and place.rooms or {}) do
            local kind = levels.isPlayed({ index = index, deep = place.deep, rooms = place.rooms }) and "Room" or "Backdrop"
            result[index] = { room = number, label = "{EditObj_Lomax." .. kind .. "} " .. number }
        end
        return result
    end,

    types = include("types")(assets),
    toolbar = {
        { "pot", "moneybag", "magicBox" }, { "enemy", "obstacle" }, { "platform", "climbing", "water" },
        { "door", "waker", "control" }, { "scenery", "other" }
    },
    toolbarItems = include("toolbarItems"),
    editors = include("editors")(assets),
}
