-- Brushes of level 10. brush/README.md describes the fields.
return include("brushes") {
    tiles = include("level10tiles"),
    shapes = include("level10shapes"),
    groups = {
        rock = { 29, 30, 33, 34, 35, 39, 42, 44, 45, 46, 47, 49, 50, 51, 52, 53, 159, 193, 218, 219, 224, 225 },
        cave = { { 10, 17 }, { 19, 27 } },
        spikes = { { 142, 144 }, 149, 150, 152, 202, 203, 206, 207 },
    },
    brushes = {
        { name = "Rock", name_PL = "Skała", icon = 51, paint = 51, inside = { 51 }, use = { "rock" }, sizes = true },
        { name = "Hole in a rock", name_PL = "Dziura w skale", icon = 223, paint = 223, reach = 0 },
        { name = "Cave", name_PL = "Jaskinia", icon = 19, paint = 19, use = { "cave", "rock" }, sizes = true },
        { name = "Dark place in a cave", name_PL = "Ciemne miejsce w jaskini", icon = 18, paint = 18, reach = 0 },
        { name = "Remove", name_PL = "Usuwanie", icon = 46, paint = wmEMPTY, use = { "rock", "cave" }, sizes = true },
        { name = "Spikes", name_PL = "Kolce", icon = 142,
            shape = { { { 142, 143, 149, 150, 202, 203 } }, { { 144, 152, 206, 207 } } }, use = { "spikes", "rock" },
            reach = { 1, 0, 1, 1 } },
        { name = "Ladder", name_PL = "Drabina", icon = 154, paint = { 153, 154, 156, 157 }, use = { { 153, 158 } },
            reach = { 0, 2, 0, 2 } },
        { name = "Ship's wheel", name_PL = "Ster", icon = 120, stamp = { { 120, 121 } } },
        { name = "Boards on rocks", name_PL = "Deski na skałach", icon = 125, stamp = "boards" },
        { name = "Upper part of a skull", name_PL = "Górna część czaszki", icon = 83, stamp = "skull" },
        { name = "Lower part of a skull", name_PL = "Dolna część czaszki", icon = 106, stamp = "jaw" },
    },
}
