-- The Adventures of MicroMan, as a map in the common format (*.map.json) with one room for each screen. Pictures are read
-- from the files next to the map, see assets.lua. The game doesn't accept properties that a kind of object doesn't have.
local assets = include("assets")
local kinds = include("kinds")

local function has(list, name)
    for _, entry in ipairs(list) do
        if entry == name then return true end
    end
    return false
end

return {
    api = 1,
    name = "MicroMan",
    offered = false, -- maps are recognized by the game named in them, and there's nothing to install
    transparent = { index = 0 },
    icons = { "../icon/ICON.ico", "ICON.ico" },
    startLogic = "Start", -- there's no such object:
    isEnd = kinds.isEnd,
    startPlace = { room = 0, x = 125, y = 242 }, -- the game always starts here
    mapFields = { "name", "author" },
    planeFields = {}, -- all rooms have one layer of the same size

    properties = include("properties"),
    collisions = include("collisions"),
    assets = assets.list,

    -- Rooms are numbered, and all of them have the same size. The one without a name is all of them as one map.
    roomLinks = { left = "left", right = "right", up = "up", down = "down" },
    roomName = function(room)
        if room.name == "" then return "{EditObj_MicroMan.WholeMap}" end
        local notes = {}
        if room.name == "1" then notes[1] = "{EditObj_MicroMan.FirstRoom}" end
        if room.name == "75" then notes[1] = "{EditObj_MicroMan.DemoRoom}" end -- the game plays by itself there
        for _, kind in ipairs({ "SaveDisk", "Transporter", "RobotBoss", "ShipBoss" }) do
            if has(room.logics, kind) then notes[#notes + 1] = "{EditObj_MicroMan." .. kind .. "}" end
        end
        return room.name .. (#notes > 0 and "  (" .. table.concat(notes, ", ") .. ")" or "")
    end,

    types = include("types")(assets, kinds),
    toolbar = { { "elevator", "block", "spring", "transporter" }, { "powerup", "energy", "disk" }, { "enemy" } },
    toolbarItems = include("toolbarItems")(kinds),
    editors = include("editors")(assets, kinds),
}
