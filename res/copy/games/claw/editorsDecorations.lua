local images = include("decorations")

local usualAnimation = "GAME_CYCLE100"
local behindZ, frontZ, customZ = 990, 5100, 1000

-- Sets shown image by image. The ones the user turns the animation on or off for are remembered.
local separate = {}
for _, imageSet in ipairs(images.separate) do separate[imageSet] = true end

-- What the logic says about the object, as far as the window shows it.
local function describeLogic(obj, highDetail, animated)
    return (highDetail and (obj.z < 4000 and "Behind" or "Front") or "") .. (animated and "Ani" or "")
end

local function setDecorationLogic(obj, v)
    local description = describeLogic(obj, v.highDetail, v.animated)
    if description == v.description then return end -- it can be one of those the window doesn't have
    v.description = description
    if v.highDetail then
        obj.logic = (obj.z < 4000 and "Behind" or "Front") .. (v.animated and "Ani" or "") .. "Candy"
    else
        obj.logic = v.animated and "AniCycle" or "DoNothing"
    end
end

local function setAnimation(obj, v)
    obj.anim = v.animated and v.animation ~= usualAnimation and v.animation or ""
end

local decoration = {
    title = "EditObj_Candy.WinCaption",
    open = function(obj, v, ctx)
        v.image = obj.imageSet
        if separate[obj.imageSet] then
            v.image = obj.imageSet .. ":" .. (obj.i < 0 and ctx.images(obj.imageSet)[1] or obj.i)
        end
        v.highDetail = obj.logic:find("Behind", 1, true) ~= nil or obj.logic:find("Front", 1, true) ~= nil
        v.animated = obj.logic:find("Ani", 1, true) ~= nil
        v.animation = obj.anim ~= "" and obj.anim or usualAnimation
        local z = obj.z
        if z == 0 and v.highDetail then z = obj.logic:find("Behind", 1, true) and behindZ or frontZ end
        v.place = z == behindZ and "behind" or z == frontZ and "front" or "custom"
        v.z = v.place == "custom" and z or customZ
        if not ctx.isNew then v.description = describeLogic({ z = z }, v.highDetail, v.animated) end
    end,
    layout = function(obj, v)
        local list = {}
        for imageSet in pairs(separate) do list[#list + 1] = imageSet end
        return {
            {
                kind = "image", id = "image", separate = list, invalid = obj.imageSet == "",
                groups = {
                    { label = "EditObj_Candy.Tab_Standard", imageSets = images.standard },
                    { label = "EditObj_Candy.Tab_Custom", prefix = "CUSTOM_" },
                    { label = "EditObj_Candy.Tab_Other" },
                }
            },
            { kind = "checkbox", id = "highDetail", label = "EditObj_Candy.HighDetail" },
            {
                kind = "choice", id = "place", label = "Z_Coord.Label",
                options = {
                    { value = "behind", label = "Z_Coord.Behind" },
                    { value = "front", label = "Z_Coord.Front" },
                    { value = "custom", label = "Z_Coord.Custom" },
                }
            },
            { kind = "number", id = "z", enabled = v.place == "custom" },
            { kind = "checkbox", id = "animated", label = "EditObj_Candy.Animated" },
            { kind = "animation", id = "animation", enabled = v.animated },
        }
    end,
    changed = function(obj, v, ctx, field)
        if field == "image" then
            local imageSet, id = v.image:match("^(.-):(%d+)$")
            imageSet = imageSet or v.image
            obj.imageSet = imageSet
            obj.i = tonumber(id) or -1
            v.animated = not id and #ctx.images(imageSet) > 1
            if v.animated then v.animation = images.animations[imageSet] or usualAnimation end
        elseif field == "place" or field == "z" then
            obj.z = v.place == "behind" and behindZ or v.place == "front" and frontZ or v.z
        elseif field == "animated" and obj.imageSet ~= "" then
            separate[obj.imageSet] = not v.animated or nil
            obj.i = v.animated and -1 or ctx.images(obj.imageSet)[1] or -1
            v.image = obj.imageSet .. (v.animated and "" or ":" .. obj.i)
        end
        setDecorationLogic(obj, v)
        if field == "image" or field == "animated" or field == "animation" then setAnimation(obj, v) end
    end,
    save = function() end,
    next = function() end,
}

-- Text made of letters, each of which is a separate object.

local fontImageSet = "GAME_FONT"
local margin, lineHeight, spaceWidth = 10, 10, 5
local symbols = ",.!?=<>()[]@#$%^&*"
local lowered = { ["."] = 3, [","] = 6 }

-- The number of a letter's image, or nil if the font doesn't have it.
local function letterImage(letter)
    if letter:find("^%a$") then return letter:upper():byte() - 64 end
    if letter:find("^%d$") then return letter:byte() - 48 + 27 end
    if letter == "'" or letter == "`" then return 37 end
    local symbol = symbols:find(letter, 1, true)
    return symbol and 36 + symbol
end

-- Letters with positions in v.letters and the size of the text in v.width and v.height.
local function arrange(v, ctx)
    v.letters = {}
    local widths = {}
    for line in (v.text .. "\n"):gmatch("(.-)\r?\n") do
        local width = 0
        for i = 1, #line do
            local letter = line:sub(i, i)
            local image = letterImage(letter)
            if letter == " " then
                width = width + spaceWidth
            elseif image then
                v.letters[#v.letters + 1] = {
                    line = #widths + 1, i = image, x = width - (letter:upper() == "I" and 2 or 0), y = lowered[letter] or 0
                }
                width = width + ctx.imageWidth(fontImageSet, image)
            end
        end
        widths[#widths + 1] = width
    end
    local longest = 0
    for _, width in ipairs(widths) do longest = math.max(longest, width) end
    for _, letter in ipairs(v.letters) do
        local gap = longest - widths[letter.line]
        local shift = v.align == "center" and math.floor(gap / 2) or v.align == "right" and gap or 0
        letter.x = letter.x + margin + shift
        letter.y = letter.y + margin + (letter.line - 1) * lineHeight
    end
    v.width, v.height = longest + 2 * margin, #widths * lineHeight + margin
end

-- The object being edited is the first letter.
local function placeFirst(obj, v)
    local first = v.letters[1]
    obj.i = first and first.i or -1
    obj.x, obj.y = v.x + (first and first.x or margin), v.y + (first and first.y or margin)
end

local text = {
    title = "EditObj_Text.WinCaption",
    single = true,
    open = function(obj, v, ctx)
        obj.logic, obj.imageSet = "DoNothing", fontImageSet
        v.x, v.y = obj.x, obj.y
        v.text = ctx.text("EditObj_Text.Sample")
        v.align = "left"
        arrange(v, ctx)
        placeFirst(obj, v)
    end,
    layout = function(obj, v)
        return {
            { kind = "text", id = "text", rows = 8, invalid = #v.letters == 0 },
            {
                kind = "choice", id = "align", label = "EditObj_Text.Align",
                options = {
                    { value = "left", icon = "TextAlign_Left" },
                    { value = "center", icon = "TextAlign_Justify" },
                    { value = "right", icon = "TextAlign_Right" },
                }
            },
        }
    end,
    changed = function(obj, v, ctx)
        arrange(v, ctx)
        placeFirst(obj, v)
    end,
    others = function(obj, v)
        local result = {}
        for i = 2, #v.letters do
            local letter = v.letters[i]
            result[i - 1] = { i = letter.i, x = v.x + letter.x, y = v.y + letter.y }
        end
        return result
    end,
    moved = function(obj, v, ctx)
        v.x, v.y = v.x + ctx.movedX, v.y + ctx.movedY
    end,
    overlay = function(obj, v)
        return {
            {
                kind = "area", x1 = v.x, y1 = v.y, x2 = v.x + v.width, y2 = v.y + v.height, color = 0xFFFF0000,
                fill = false
            },
        }
    end,
    save = function() end,
}

return { decoration = decoration, text = text }
