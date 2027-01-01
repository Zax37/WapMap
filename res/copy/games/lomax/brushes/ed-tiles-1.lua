return include("chains") {
    layer = "ED-TILES-1", tiles = include("edtiles"), scenery = include("scenery"), near = 5, reach = 40,
    brushes = {
        { name = "Ground", name_PL = "Ziemia", icon = 21, ground = "g" },
        { name = "Horns", name_PL = "Rogi", icon = 110, thing = "horns" },
        { name = "Horn", name_PL = "Róg", icon = 117, thing = "horn" },
        { name = "Horn on a way up", name_PL = "Róg na podejściu", icon = 158, thing = "left horn" },
        { name = "Horn on a way down", name_PL = "Róg na zejściu", icon = 101, thing = "right horn" },
    },
}
