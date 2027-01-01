return include("chains") {
    layer = "BONUS-TILES-1", tiles = include("bonustiles"), scenery = include("scenery"), near = 2, reach = 30,
    brushes = {
        { name = "Coins", name_PL = "Monety", icon = 17, ground = "g" },
        { name = "Big chest", name_PL = "Duża skrzynia", icon = 82, thing = "big chest" },
        { name = "Small chest", name_PL = "Mała skrzynia", icon = 64, thing = "small chest" },
        { name = "Pile of old coins", name_PL = "Stos starych monet", icon = 3, thing = "cone" },
    },
}
