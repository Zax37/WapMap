-- The Adventures of Lomax, as maps in the common format (*.map.json). Kinds of objects and all pictures are read from the
-- files next to the map, see assets.lua.
local assets = include("assets")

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

    properties = {
        { name = "flags", field = "smarts" },
        { name = "params", fields = { "user1", "user2", "user3", "user4", "user5", "user6", "user7", "user8" } },
        { name = "link", field = "powerup", reference = true, flagProperty = "flags", flag = 32768 },
    },
    collisions = include("collisions"),
    assets = assets.list,

    -- Rooms only have numbers, so the menu tells what they are by their size and doors.
    roomName = function(room)
        local text = room.name .. "  (" .. room.width .. " x " .. room.height .. ")"
        if has(room.logics, "Start") then text = text .. "  {EditObj_Lomax.Start}" end
        if has(room.logics, "Finish") then text = text .. "  {EditObj_Lomax.Finish}" end
        return text
    end,

    types = include("types")(assets),
    toolbar = { { "pot", "waker" }, { "music", "timer" }, { "other" } },
    toolbarItems = include("toolbarItems")(assets),
    editors = include("editors")(assets),
}
