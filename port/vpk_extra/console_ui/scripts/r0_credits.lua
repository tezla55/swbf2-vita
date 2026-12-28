
if CreditLines and not r0credits_done then
  r0credits_done = 1
  local add = {
    {}, {}, {},
    { str = "PlayStation Vita Port", font = "gamefont_medium", ColorB = 0 },
    {},
    { str = "Developed by" },
    { str = "Tezla55" },
    {},
    { str = "Development Assistance and QA", font = "gamefont_medium", ColorB = 0 },
    {},
    { str = "Firepetapack" },
    {},
    { str = "Libraries and References", font = "gamefont_medium", ColorB = 0 },
    {},
    { str = "LibSWBF2 - Ben1138 and contributors" },
    { str = "vitaGL - Rinnegatamante and contributors" },
    { str = "BF2GameExt - S1thK3nny, based on PrismaticFlower's work" },
    { str = "swbf2decomp - Gametoast and contributors" },
    { str = "SWBF2Phoenix (documentation) - Ben1138" },
    { str = "openbf (documentation) - sprucey149" },
    { str = "FFmpeg - the FFmpeg developers" },
    { str = "VitaSDK - the VitaSDK team" },
  }
  for i = table.getn(add), 1, -1 do table.insert(CreditLines, 5, add[i]) end
end
if ifs_credits and ifs_credits.Lines and ifs_credits.Lines.l1 and ifs_credits.Lines.l1.x then
  local w = ScriptCB_GetScreenInfo()
  local old = ifs_credits.fTextX
  ifs_credits.fTextX = w * 0.5 + ifs_credits.Lines.l1.x
  if R0_Log then R0_Log("CREDITS fTextX " .. tostring(old) .. " -> " .. tostring(ifs_credits.fTextX)) end
end
