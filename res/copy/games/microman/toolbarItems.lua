-- What the toolbar buttons are and how the objects they add start out. Icons are in the toolbar directory.
return function(kinds)

local function button(name, kind)
    return {
        caption = "EditObj_MicroMan." .. name,
        create = function(obj)
            if kind then kinds.create(obj, kind) else obj.logic = "" end
        end,
    }
end

return {
    elevator = button("Elevator", "Elevator"),
    block = button("FadeBlock", "FadeBlock"),
    spring = button("Spring", "Spring"),
    transporter = button("Transporter", "Transporter"),
    powerup = button("Powerup", "Powerup"),
    energy = button("Energy", "Energy"),
    disk = button("SaveDisk", "SaveDisk"),
    enemy = button("Enemy"), -- its window asks for the kind
}

end
