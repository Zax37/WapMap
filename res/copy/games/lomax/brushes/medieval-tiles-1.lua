return include("chains") {
    layer = "MEDIEVAL-TILES-1", tiles = include("medievaltiles"), near = 5, reach = 40, split = { w = 15 },
    brushes = {
        { name = "Ground", name_PL = "Ziemia", icon = 29, ground = "g" },
        { name = "White rocks", name_PL = "Białe skały", icon = 1061, ground = "w", flat = true },
        { name = "Tree", name_PL = "Drzewo", icon = 200, thing = "tree" },
        { name = "Berry tree on white rocks", name_PL = "Drzewko z owocami na białych skałach", icon = 996, thing = "berry tree" },
        { name = "Big stone", name_PL = "Duży kamień", icon = 142, thing = "big stone" },
        { name = "Small stone", name_PL = "Mały kamień", icon = 129, thing = "small stone" },
        { name = "Stones in the grass", name_PL = "Kamienie w trawie", icon = 330, thing = "bare stones" },
        { name = "Vine", name_PL = "Pnącze", icon = 22, thing = { "vine", "other vine" } },
        { name = "Sharpened trunk", name_PL = "Zaostrzony pień", icon = 830, thing = "trunk" },
    },
}
