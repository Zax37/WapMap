return include("chains") {
    tiles = include("medievaltiles"), near = 5, reach = 40,
    brushes = {
        { name = "Ground", name_PL = "Ziemia", icon = 29, ground = "g" },
        { name = "Tree", name_PL = "Drzewo", icon = 200, thing = "tree" },
        { name = "Big stone", name_PL = "Duży kamień", icon = 142, thing = "big stone" },
        { name = "Small stone", name_PL = "Mały kamień", icon = 129, thing = "small stone" },
    },
}
