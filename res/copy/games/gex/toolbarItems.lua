-- What the toolbar buttons are and how the objects they add start out. Icons are in the toolbar directory.
return function(assets, objects)

-- Every level numbers its types in its own way, so the type comes from the objects that the level already has. Without
-- one the window asks for it.
local function button(name, value, prepare)
    return {
        caption = "EditObj_Gex." .. name,
        create = function(obj)
            obj.z = 1
            if value and assets.typeOf[value] then
                obj.logic = assets.typeOf[value]
                objects.prepare(obj, assets.usual[obj.logic])
            else
                obj.logic = ""
            end
            if value then obj.smarts = objects.join(value, objects.isFromStart(obj)) end
            if prepare then prepare(obj) end
        end,
    }
end

return {
    fly = button("Fly", 0x137),
    power = button("Power", nil, function(obj)
        obj.logic = objects.markType
        objects.setPower(obj, objects.powers[1])
    end),
    door = button("Door", 0x73),
    checkpoint = button("Checkpoint", 0x101),
    television = button("Television", 0x70),
    platform = button("Platform", 0x78),
    other = button("Other"),
}

end
