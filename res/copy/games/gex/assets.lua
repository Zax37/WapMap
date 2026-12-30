-- What the editor shows: sheets of tiles and pictures that the game's converter writes next to the map.
local assets = {
    first = {},     -- the animation each type begins with
    positions = {}, -- by type: which image of its set an animation is
    usual = {},     -- by type: an object as the original level has most of them
    typeOf = {},    -- by value: the type that has it most often
    values = nil,   -- by value + 1: what the game's program does with it
    levels = {},    -- options with all levels of the game
}

-- The editor adds "GAME_" to the names of sets from the list.
function assets.imageSet(kind) return "GAME_TYPE " .. kind end
assets.powers = "GAME_POWERS"
assets.markers = "GAME_MARKERS'"

local markers = { "object", "start", "scenery", "speech", "clock", "camera", "fence", "place", "road" }
for i, name in ipairs(markers) do markers[name] = i end
local markerSize = 24
function assets.marker(name) return { imageSet = assets.markers, frame = markers[name] or 1 } end

-- A part is { picture, x, y, shade, 1 upside down + 2 mirrored }, without zeros at the end.
local function image(sheet, pictures, frame)
    local parts = {}
    for _, part in ipairs(frame.parts or {}) do
        local place = pictures[part[1] + 1]
        if place and place[3] > 0 then
            local look = part[5] or 0
            parts[#parts + 1] = {
                file = sheet, x = place[1], y = place[2], width = place[3], height = place[4],
                offsetX = part[2] or 0, offsetY = part[3] or 0,
                flipX = math.floor(look / 2) % 2 == 1, flipY = look % 2 == 1,
            }
        end
    end
    return #parts > 0 and parts or nil
end

-- Follows the script of a type to the first picture that it shows.
local function firstAnimation(kind, scripts)
    local at, steps = kind.threads and kind.threads[1], 0
    while at and at >= 0 and scripts[at + 1] and steps < 100 do
        local line = scripts[at + 1]
        local name = line[1]
        if name == "show" or name == "frame" then return line[2] or 0 end
        if name == "stop" or name == "return" or name == "showNext" or name == "frameNext" or name == "make" then return 0 end
        at = name == "goto" and line[2] or at + 1
        steps = steps + 1
    end
    return 0
end

-- What most objects of a type are, so that a new one works like them.
local function countObjects(layers)
    local counts, values = {}, {}
    for _, layer in ipairs(layers or {}) do
        for _, object in ipairs(layer.objects or {}) do
            local own = object.properties or {}
            local kind, value = object.type, own.value or 0
            counts[kind] = counts[kind] or {}
            local same = counts[kind][value]
            if not same then
                same = { number = 0, value = value, flags = own.flags or 0, registers = own.registers or {} }
                counts[kind][value] = same
            end
            same.number = same.number + 1
            local plain = value % 16384
            values[plain] = values[plain] or {}
            values[plain][kind] = (values[plain][kind] or 0) + 1
        end
    end
    -- The smaller one when there are as many, so that it's always the same.
    for kind, list in pairs(counts) do
        local best
        for _, entry in pairs(list) do
            if not best or entry.number > best.number or entry.number == best.number and entry.value < best.value then best = entry end
        end
        assets.usual[kind] = best
    end
    for value, list in pairs(values) do
        local best
        for kind, number in pairs(list) do
            if not best or number > list[best] or number == list[best] and kind < best then best = kind end
        end
        assets.typeOf[value] = best
    end
end

function assets.list(map)
    local result = { tileSets = {}, images = {}, logics = {} }
    assets.first, assets.positions, assets.usual, assets.typeOf = {}, {}, {}, {}
    local resources = map.resources

    if type(resources.tiles) == "string" then
        for _, set in ipairs(map.tileSets) do result.tileSets[set] = { file = resources.tiles } end
    end

    local level = type(resources.types) == "string" and map.readJson(resources.types)
    if level then
        for i, kind in ipairs(level.types or {}) do
            local name = tostring(i - 1)
            result.logics[i] = name
            local images, position = {}, {}
            local count = 0
            for number, frames in ipairs(kind.animations or {}) do
                for _, frame in ipairs(frames) do
                    local parts = image(resources.objects, level.pictures, frame)
                    if parts then
                        images[number] = parts
                        position[number - 1] = count
                        count = count + 1
                        break
                    end
                end
            end
            if count > 0 then
                result.images["TYPE " .. name] = images
                local first = firstAnimation(kind, level.scripts or {})
                if not position[first] then
                    first = 0
                    while not position[first] do first = first + 1 end
                end
                assets.first[name], assets.positions[name] = first, position
            end
        end
        local original = map.readJson((resources.types:gsub("%.json$", ".map.json")))
        if original then countObjects(original.layers) end
    end

    local game = map.readJson("../GAME.json") or {}
    assets.values, assets.levels = game.values, {}
    for i, level in ipairs(game.levels or {}) do
        if type(level[1]) == "string" then assets.levels[#assets.levels + 1] = { value = i - 1, label = level[1] } end
    end

    local hero = map.readJson("../HERO.json")
    local powers = hero and hero.animations and hero.animations[1]
    if powers then
        local images = {}
        for number, frame in ipairs(powers) do images[number] = image("../HERO.png", hero.pictures, frame) end
        result.images["POWERS"] = images
    end

    local own = {}
    for i = 1, #markers do
        own[i] = { {
            file = "markers.png", own = true, x = (i - 1) * markerSize, y = 0, width = markerSize, height = markerSize,
            offsetX = -markerSize / 2, offsetY = -markerSize / 2,
        } }
    end
    result.images["MARKERS'"] = own
    return result
end

return assets
