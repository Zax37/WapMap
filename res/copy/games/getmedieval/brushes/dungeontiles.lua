-- Made from the original maps by tools/brushes/getmedieval.py: which tile goes with which neighbours.
-- dungeon.lua describes the keys.
return {
    walls = {
        [".F.FF.F."] = 1, [".F.FF.W."] = 2, [".F.FW.F."] = 3, [".F.FW.WF"] = 10, [".F.FW.WW"] = 35, [".F.HW.F."] = 64,
        [".F.HW.WW"] = 64, [".F.WF.F."] = 5, [".F.WFFW."] = 9, [".F.WFWW."] = 38, [".F.WH.F."] = 63, [".F.WHWW."] = 63,
        [".F.WW.F."] = 6, [".F.WWFWF"] = 14, [".F.WWFWW"] = 21, [".F.WWWWF"] = 20, [".F.WWWWW"] = 47, [".V.FF.W."] = 68,
        [".V.WFWW."] = 68, [".W.FF.F."] = 4, [".W.FF.V."] = 67, [".W.FF.W."] = 7, [".WFFW.F."] = 11, [".WFFW.WF"] = 15,
        [".WFFW.WW"] = 24, [".WWFW.F."] = 39, [".WWFW.WF"] = 23, [".WWFW.WW"] = 44, ["FW.WF.F."] = 8, ["FW.WFFW."] = 13,
        ["FW.WFWW."] = 27, ["FWFWW.F."] = 12, ["FWFWWFWF"] = 16, ["FWFWWFWW"] = 32, ["FWFWWWWF"] = 33, ["FWFWWWWW"] = 19,
        ["FWWWW.F."] = 17, ["FWWWWFWF"] = 29, ["FWWWWFWW"] = 28, ["FWWWWWWF"] = 34, ["FWWWWWWW"] = 41, ["WW.WF.F."] = 42,
        ["WW.WFFW."] = 26, ["WW.WFWW."] = 45, ["WWFWW.F."] = 18, ["WWFWWFWF"] = 30, ["WWFWWFWW"] = 31, ["WWFWWWWF"] = 25,
        ["WWFWWWWW"] = 40, ["WWWWW.F."] = 46, ["WWWWWFWF"] = 22, ["WWWWWFWW"] = 37, ["WWWWWWWF"] = 36, ["WWWWWWWW"] = 43,
    },
    floors = {
        ["FFF00"] = 125, ["FFF01"] = 127, ["FFF10"] = 126, ["FFF11"] = 128, ["FFW00"] = 83, ["FFW01"] = 107, ["FFW10"] = 95, ["FFW11"] = 119,
        ["FHH00"] = 78, ["FHH01"] = 102, ["FHH10"] = 90, ["FHH11"] = 114, ["FHW00"] = 79, ["FHW01"] = 103, ["FHW10"] = 91, ["FHW11"] = 115,
        ["FWF00"] = 84, ["FWF01"] = 108, ["FWF10"] = 96, ["FWF11"] = 120, ["FWH00"] = 77, ["FWH01"] = 101, ["FWH10"] = 89, ["FWH11"] = 113,
        ["FWW00"] = 86, ["FWW01"] = 110, ["FWW10"] = 98, ["FWW11"] = 122, ["VVF00"] = 81, ["VVF01"] = 105, ["VVF10"] = 93, ["VVF11"] = 117,
        ["VWF00"] = 82, ["VWF01"] = 106, ["VWF10"] = 94, ["VWF11"] = 118, ["WFF00"] = 85, ["WFF01"] = 109, ["WFF10"] = 97, ["WFF11"] = 121,
        ["WFW00"] = 88, ["WFW01"] = 112, ["WFW10"] = 100, ["WFW11"] = 124, ["WVF00"] = 80, ["WVF01"] = 104, ["WVF10"] = 92, ["WVF11"] = 116,
        ["WWF00"] = 87, ["WWF01"] = 111, ["WWF10"] = 99, ["WWF11"] = 123, ["WWW00"] = 88, ["WWW01"] = 112, ["WWW10"] = 100, ["WWW11"] = 124,
    },
}
