-- What the editor shows: sheets of tiles and pictures that the converter writes next to the map.
local hints = include("hints")
local kinds = include("kinds")
local levels = include("levels")

local assets = { counts = {} } -- how many parameters each kind has, as far as it's known

local lastOfFrame, flipX, flipY = 128, 8, 16
local palettesOfRoom = 10

-- Some names differ only in the size of letters, and the editor doesn't tell these apart.
local function setName(kind)
    return kind:upper() .. (kind:find(" %u") and "'" or "")
end

-- The editor adds "GAME_" to the names of sets from the list.
function assets.imageSet(kind) return "GAME_" .. setName(kind) end

-- Objects without a picture of their own get one of these; the images are in markers.png.
local markersSet = "MARKERS'"
assets.markers = "GAME_" .. markersSet
local markers = { "object", "start", "finish", "waker", "pot", "timer", "music", "camera" }
for i, name in ipairs(markers) do markers[name] = i end
local markerSize = 24

-- Kinds that only do something are recognized by the marker of what they do.
local markerOf = {
    Pots = "pot", Generator = "waker", Timer = "timer", Music = "music", Start = "start", Finish = "finish",
    ScrollMap = "camera", Scrollmap = "camera", ForceScrolling = "camera", Lock = "camera", ["Zoom Colors"] = "camera",
}

function assets.picture(kind, ctx)
    local set = assets.imageSet(kind)
    if ctx.hasImageSet(set) then return { imageSet = set, frame = 1 } end
    return { imageSet = assets.markers, frame = markers[markerOf[kind] or "object"] }
end

assets.defaultReach = 64 -- of a waker that has 0

function assets.marker(name) return markers[name] end

-- The second kind of the same name is called "Spikes 2".
local function eachKind(world, f)
    local seen = {}
    for _, kind in ipairs(world.kinds or {}) do
        seen[kind.name] = (seen[kind.name] or 0) + 1
        f(seen[kind.name] == 1 and kind.name or kind.name .. " " .. seen[kind.name], kind)
    end
end

-- Pictures of the sides of things that the game shows in perspective, one in each frame.
local function surfacesName(kind) return kind .. " surfaces" end
function assets.surfaces(kind) return assets.imageSet(surfacesName(kind)) end

-- Other motions that only the paths of platforms need.
local pathMotions = { "PART", "TREE", "LIFT" }
local function motionName(kind, motion) return kind .. " " .. motion:lower() end
function assets.motionSet(kind, motion) return assets.imageSet(motionName(kind, motion)) end

local function getMotion(kind, name)
    for _, motion in ipairs(kind.motions or {}) do
        if motion.name == name then return motion end
    end
end

local function addImages(images, name, kind, world, prefix, firstRow, motion)
    local frames, parts = {}, {}
    motion = motion or kind.motions and kind.motions[1]
    for _, entry in ipairs(motion and motion.parts or {}) do
        local animation, frame, x, y, look = entry[1], entry[2], entry[3], entry[4], entry[5]
        local picture = world.pictures and world.pictures[tostring(animation)]
        local place = picture and picture.frames[frame]
        if place then
            parts[#parts + 1] = {
                file = prefix .. "-pictures-" .. picture.palette .. ".png",
                palette = prefix .. "-palettes.png", row = firstRow + picture.palette,
                x = place[1], y = place[2], width = place[3], height = place[4],
                offsetX = x, offsetY = y, -- the last two numbers of a place are only for loose pieces
                flipX = math.floor(look / flipX) % 2 == 1, flipY = math.floor(look / flipY) % 2 == 1,
            }
        end
        if math.floor(look / lastOfFrame) % 2 == 1 then
            if #parts > 0 then frames[#frames + 1] = parts end
            parts = {}
        end
    end
    if #parts > 0 then frames[#frames + 1] = parts end
    if #frames > 0 then images[setName(name)] = frames end
end

function assets.list(map)
    local result = { tileSets = {}, images = {}, logics = {} }
    local firstRow = levels.colorsOf(map.room.map, map.room.number) * palettesOfRoom

    for _, set in ipairs(map.tileSets) do
        local prefix, palette = set:match("^(.*)%-tiles%-(%d+)$")
        if prefix then
            result.tileSets[set] = {
                file = set .. ".png", palette = prefix .. "-palettes.png", row = firstRow + tonumber(palette)
            }
        end
    end

    local file = map.resources.world
    local world = type(file) == "string" and map.readJson(file)
    if world then
        local prefix = file:gsub("%.json$", "")
        eachKind(world, function(name, kind)
            result.logics[#result.logics + 1] = name
            assets.counts[name] = kind.params
            addImages(result.images, name, kind, world, prefix, firstRow)
            local surfaces = getMotion(kind, "SURF")
            if surfaces then addImages(result.images, surfacesName(name), kind, world, prefix, firstRow, surfaces) end
            for _, motionToShow in ipairs(kinds.categoryOf(name) == "platform" and pathMotions or {}) do
                local motion = getMotion(kind, motionToShow)
                if motion then
                    addImages(result.images, motionName(name, motionToShow), kind, world, prefix, firstRow, motion)
                end
            end
        end)
    end

    -- The pot that comes out of the ground is the same in all worlds.
    local main = map.readJson("MAIN.json")
    if main then
        eachKind(main, function(name, kind)
            if name == "Krug" then addImages(result.images, name, kind, main, "MAIN", 0) end
        end)
        hints.addImages(result.images, main, function(kind)
            local images = {}
            addImages(images, kind.name, kind, main, "MAIN", 0)
            return images[setName(kind.name)]
        end)
    end

    local own = {}
    for i = 1, #markers do
        own[i] = { {
            file = "markers.png", own = true, x = (i - 1) * markerSize, y = 0, width = markerSize, height = markerSize,
            offsetX = -markerSize / 2, offsetY = -markerSize / 2,
        } }
    end
    result.images[markersSet] = own
    return result
end

return assets
