-- What the editor shows: pictures from the sheet that the game's converter writes next to the map.
local kinds = include("kinds")

local assets = {}

-- The editor adds "GAME_" to the names of sets from the list, also to those in the map.
assets.markers = "GAME_MARKERS'"
local markerSize = 24

-- Objects are placed by their center, tiles by their corner.
local function part(sheet, place, centered, mirrored)
    return {
        file = sheet, x = place.x, y = place.y, width = place.w, height = place.h, flipX = mirrored,
        offsetX = centered and 1 - math.floor(place.w / 2) or 0, offsetY = centered and 1 - math.floor(place.h / 2) or 0,
    }
end

local function readSets(file, map)
    local bundle = type(file) == "string" and map.readJson(file)
    if not bundle or type(bundle.frames) ~= "table" then return {} end
    local sets = {}
    for _, frame in ipairs(bundle.frames) do
        local set, number = tostring(frame.filename):match("^(SET%d+)_FRAME(%d+)$")
        if set and frame.frame then
            sets[set] = sets[set] or {}
            sets[set][tonumber(number)] = frame.frame
        end
    end
    return sets, bundle.image
end

function assets.list(map)
    local result = { tileSets = {}, images = {}, logics = kinds.names }
    local sets, sheet = readSets(map.resources.pictures, map)
    for name, frames in pairs(sets) do
        local images = {}
        for number, place in pairs(frames) do images[number] = { part(sheet, place, true) } end
        result.images[name] = images
    end
    for _, name in ipairs(map.tileSets) do
        local frames = sets[name]
        if frames then
            -- Numbers past the last picture are the same pictures mirrored.
            local tiles = {}
            for number, place in ipairs(frames) do
                tiles[number] = { part(sheet, place, false) }
                tiles[number + #frames] = { part(sheet, place, false, true) }
            end
            result.tileSets[name] = { tiles = tiles }
        end
    end
    result.images["MARKERS'"] = { { {
        file = "markers.png", own = true, x = 0, y = 0, width = markerSize, height = markerSize,
        offsetX = -markerSize / 2, offsetY = -markerSize / 2,
    } } }
    return result
end

return assets
