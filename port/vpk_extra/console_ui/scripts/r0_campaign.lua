
local s = ifs_campaign_battle

if s and not s.R0Pad and not s.R0Console then
  s.R0Pad = 1
  local oa, om, ob, oe = s.Input_Accept, s.Input_Misc, s.Input_Back, s.Enter
  s.Input_Accept = function(this, j)
    if this.CurButton ~= "_back" and this.CurButton ~= "_next" then this.CurButton = "_accept" end
    return oa(this, j)
  end
  s.Input_Misc = function(this, j, b) return om(this, j, true) end
  s.Input_Back = function(this, j, b) return ob(this, j, true) end
  s.Enter = function(this, bFwd)
    oe(this, bFwd)
    if this.action and this.action.accept then
      IFButton_fnSelect(this.action.accept, 1)
      this.CurButton = "_accept"
    end
  end
end
