-- What the toolbar buttons are and how the objects they add start out. Icons are the images that these objects have on the map.
return function(assets)

local function button(text, logic, imageSet, frame, prepare)
    return {
        imageSet = imageSet, frame = frame,
        caption = "EditObj_Lomax." .. text,
        create = function(obj)
            obj.logic = logic
            if prepare then prepare(obj) end
        end,
    }
end

local markers, marker = assets.markers, assets.marker

return {
    pot = button("Pot", "Pots", assets.imageSet("Krug"), 1),
    waker = button("Waker", "Generator", markers, marker("waker"), function(obj) obj.user1 = 96 end),
    music = button("Music", "Music", markers, marker("music"), function(obj) obj.user1 = 1 end),
    timer = button("Timer", "Timer", markers, marker("timer"), function(obj) obj.user1 = 60 end),
    other = button("Other", "", markers, marker("object")), -- its window asks for the kind
}

end
