-- Brushes of level 14. brush/README.md describes the fields.
return include("brushes") {
    tiles = include("level14tiles"),
    shapes = include("level14shapes"),
    groups = {
        rock = { { 1, 8 }, 10, 14, 18, 24, 26, 38, 63, 64 },
        lake = { 9, { 43, 47 }, 60, 61 },
        fall = { { 40, 42 }, 44, 46, { 48, 52 } },
    },
    brushes = {
        { name = "Rock", name_PL = "Skała", icon = 10, paint = 10, use = { "rock" }, sizes = true },
        { name = "Remove", name_PL = "Usuwanie", icon = 2, paint = wmEMPTY, use = { "rock" }, sizes = true },
        { name = "Lava", name_PL = "Lawa", icon = 45, shape = { { { 43, 47, 60, 61, 41 } }, { 45 }, { 9 } },
            use = { "lake", "rock", 41 }, reach = { 2, 0, 2, 0 } },
        { name = "Falling lava", name_PL = "Spadająca lawa", icon = 41, shape = { { { 40, 41 }, { 41, 42 } } },
            use = { "fall" }, reach = { 1, 1, 1, 1 } },
        { name = "Ladder", name_PL = "Drabina", icon = 58, paint = { 58, 65 }, use = { 58, 59, 65 },
            reach = { 0, 2, 0, 2 } },
        { name = "Face in a ceiling", name_PL = "Twarz w suficie", icon = 55, paint = 55, reach = 0 },
        { name = "Grate in a floor", name_PL = "Krata w podłodze", icon = 57, paint = 57, reach = 0 },
        { name = "Ring on the right", name_PL = "Obręcz po prawej", icon = 62, paint = 62, reach = 0 },
        { name = "Ring on the left", name_PL = "Obręcz po lewej", icon = 66, paint = 66, reach = 0 },
    },
}
