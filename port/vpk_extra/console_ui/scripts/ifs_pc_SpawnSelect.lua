
function ifs_pc_SpawnSelect_fnBuildScreen(this, mode)

	this.Info = NewIFContainer {
		ScreenRelativeX = 0.0,
		ScreenRelativeY = 0.0,
		inert = 1,
	}

	this.BotInfo = NewIFContainer {
		ScreenRelativeX = 1.0,
		ScreenRelativeY = 1.0,
		inert = 1,
	}

	local w,h = ScriptCB_GetSafeScreenInfo()
	local MAX_CLASS_SLOTS = 10

	local numSlots = math.min( math.max(7, GetTeamClassCount(1), GetTeamClassCount(2)), MAX_CLASS_SLOTS )

	local numClassesTeam1 = GetTeamClassCount(1)
	local numClassesTeam2 = Get

	local boxw, boxh, texth

	boxw = w * 0.35
	boxh = h * 0.03
	local sideh =	h * 0.15
	local sidew =   w * 0.1

	local okcancelw = w * 0.2
	local okcancelh = h * 0.03

	local unitcountw = w * 0.3
	local unitcounth = h * 0.2

	local fontsize = "gamefont_tiny"
	local smallfontsize = "gamefont_tiny"
	local screenWidth, screenHeight = ScriptCB_GetScreenInfo()
	if screenHeight > 600 and screenHeight < 960 then
		fontsize = "gamefont_medium"
		smallfontsize = "gamefont_tiny"
	elseif screenHeight >= 960 then
		fontsize = "gamefont_large"
		smallfontsize = "gamefont_medium"
	end

	local SideXOffset = w * .1
	local SideYOffest = h * .17

	local buttonlabelheight = ScriptCB_GetFontHeight(fontsize) + 3
	local SlotYOffset = 15 + buttonlabelheight
	local SlotUnitNameOffsetX = w * .05
	local SlotTextOffsetX = SlotUnitNameOffsetX + 20

	local textheight = h/numSlots - boxh - buttonlabelheight

	local popupWidth  = w * .3
	local popupHeight = h * .15
	local leftsideRot = 35

	Icon0PosX = w/2
	Icon1PosX = w/2

	this.Info.SideIcon0 = NewBorderRect
	{
			ZPos = 190,
			x = w/2,
			y = SideYOffest,
			width = sidew*2,
			height = sideh,
			alpha = 0,
	}
	this.Info.SideIcon1 = NewBorderRect
	{
			ZPos = 190,
			x = w/2,
			y = SideYOffest,
			width = sidew * 2,
			height = sideh,
			alpha = 0,
	}

	this.Info.SideModel0 = NewIFModel {
		x = 0.0, y = 0.0,

		scale = 1.0,
		OmegaY = -0.3,
		lighting = 1,
		ColorR = 76, ColorG = 180, ColorB = 255,
	}
	this.Info.SideModel1 = NewIFModel {
		x = 0.0, y = 0.0,

		scale = 1.0,
		OmegaY = -0.3,
		lighting = 1,
		ColorR = 76, ColorG = 180, ColorB = 255,
	}

	local okYPos = h - 0.1*h
	this.Info.Ok = NewPCIFButton
	{
		x = w/2,
		y = okYPos,

		btnw = okcancelw,
		btnh = okcancelh,
		font = "gamefont_large",
		bg_width = okcancelw,
		string = "ifs.SpawnDisplay.Spawn",
	}

	this.Info.UnitCount = NewIFText
	{
		x = w/2 - unitcountw/2,
		y = okYPos - unitcounth,
		font = fontsize,
		halign = "hcenter",
		valign = "bottom",

		textw = unitcountw,
		texth = unitcounth,
		font = fontsize,
		style = "shadow",
		ColorR = 255, ColorG = 255, ColorB = 255,
		flashy = 0,
	}

	local nameFont, gearFont = "gamefont_medium", "gamefont_small"
	local gearH = ScriptCB_GetFontHeight(gearFont) * 5 + 10
	local listTop = 12
	local rowH = (h - listTop - gearH - 34) / numSlots
	if rowH > 46 then rowH = 46 end
	local boxH = rowH - 4
	local panelY = listTop + rowH * numSlots + 8 + gearH * 0.5

	this.Info.GearPanel = NewButtonWindow
	{
		ZPos = 205,
		x = boxw * 0.5,
		y = panelY,
		width = boxw,
		height = gearH,
	}

	local i
	for i = 0,MAX_CLASS_SLOTS-1 do
		local tag = string.format("SlotWindow%d",i)
		local rowY = listTop + (i + 0.5) * rowH

		this.Info[tag] = NewButtonWindow
		{
			ZPos = 200,
			x = boxw * 0.5,
			y = rowY,
			width = boxw,
			height = boxH,
			titleText = "ifs.profile.list",
			font = nameFont,
			buttonHeightPad = 1,
			buttonGutter = 1,
		}
		local title = this.Info[tag].titleBarElement
		title.x = boxw * -0.5 + 14
		title.y = boxH * -0.5
		title.textw = boxw - 20
		title.texth = boxH
		title.halign = "left"
		title.valign = "vcenter"
		title.bgleft, title.bgmid, title.bgright = nil, nil, nil
		title.nocreatebackground = 1
		title.textcolorr, title.textcolorg, title.textcolorb = 255, 255, 255

		this.Info[tag].bHotspot = 1
		this.Info[tag].fHotspotX = -0.5 * boxw
		this.Info[tag].fHotspotY = -0.5 * rowH
		this.Info[tag].fHotspotW = boxw
		this.Info[tag].fHotspotH = rowH

		this.Info[tag].InfoText = NewIFText
		{
			x = boxw * -0.5 + 14,
			y = panelY - rowY - gearH * 0.5 + 5,
			halign = "left",
			valign = "top",
			textw = boxw - 20,
			texth = gearH - 10,
			font = gearFont,
			string = "InfoText",
			ColorR = 255, ColorG = 255, ColorB = 255,
			flashy = 0,
			nocreatebackground = 1,
		}
	end

	local function help(tag, x, icon, str)
		this[tag] = NewHelptext { ScreenRelativeX = 0.0, ScreenRelativeY = 0.0, x = x, y = h - 8,
			buttonicon = icon or "btna", string = "common.accept" }
		if not icon then this[tag].icon = nil end
		this.R0Help = this.R0Help or {}
		this.R0Help[tag] = str
	end

	help("HelpUnit", -20, nil, "\137\138 Unit")
	help("HelpPost", w * 0.20, nil, "\141 Command Post")
	help("HelpSide", w * (r0cs.lang() ~= 0 and 0.75 or 0.80), nil, "\132 Change side")
end

function ifs_pc_spawnselect_animateicons(activeSide)
	local this = ifs_pc_SpawnSelect

	this.activeSide = activeSide

	local w,h = ScriptCB_GetSafeScreenInfo()
	local SideYOffest = h * .17
	local Icon0PosX = w/2
	local Icon1PosX = w/2

	local resScale = w / 800

	if(activeSide < 0.5) then
		AnimationMgr_AddAnimation(this.Info.SideModel0,{ fTotalTime = 0.75,fStartAlpha = 0.0, fEndAlpha = 1,
									fStartX = Icon0PosX,fEndX = Icon0PosX,
									fStartY = SideYOffest,fEndY = SideYOffest,
									fStartW = 0.25*resScale,fStartH = 0.25*resScale,fEndW   = 0.5*resScale,fEndH   = 0.5*resScale,})
		AnimationMgr_AddAnimation(this.Info.SideModel1,{ fTotalTime = 0.75,fStartAlpha = 1, fEndAlpha = 0.0,
									fStartX = Icon1PosX,fEndX = Icon1PosX,
									fStartY = SideYOffest,fEndY = SideYOffest,
									fStartW = 0.5*resScale,fStartH = 0.5*resScale,fEndW   = 0.25*resScale,fEndH   = 0.25*resScale,})
	else
		AnimationMgr_AddAnimation(this.Info.SideModel0,{ fTotalTime = 0.75,fStartAlpha = 1, fEndAlpha = 0.0,
									fStartX = Icon0PosX,fEndX = Icon0PosX,
									fStartY = SideYOffest,fEndY = SideYOffest,
									fStartW = 0.5*resScale,fStartH = 0.5*resScale,fEndW   = 0.25*resScale,fEndH   = 0.25*resScale,})
		AnimationMgr_AddAnimation(this.Info.SideModel1,{ fTotalTime = 0.75,fStartAlpha = 0.0, fEndAlpha = 1,
									fStartX = Icon1PosX,fEndX = Icon1PosX,
									fStartY = SideYOffest,fEndY = SideYOffest,
									fStartW = 0.25*resScale,fStartH = 0.25*resScale,fEndW   = 0.5*resScale,fEndH   = 0.5*resScale,})
	end

	IFModel_fnSetOmegaY(this.Info.SideModel0,-10)
	IFModel_fnSetOmegaY(this.Info.SideModel1,-10)
	this.IconModelFastMode = 1
end

ifs_pc_SpawnSelect = _G.NewIFShellScreen
{
	nologo = 1,
	bNohelptext_accept = 1,
	bNohelptext_backPC = nil,
	bDimBackdrop = nil,

	Enter = function(this, bFwd)
		gIFShellScreenTemplate_fnEnter(this, bFwd)

		for tag, str in this.R0Help do
			if this[tag] and type(str) == "string" then
				local cut = string.find(str, " ", 1, 1)
				str = string.sub(str, 1, cut) .. r0cs.T(string.sub(str, cut + 1))
				IFText_fnSetUString(this[tag].helpstr, ScriptCB_tounicode(str))
			end
		end

		local ok = this.Info.Ok and this.Info.Ok.label
		if ok then
			local word = ScriptCB_ununicode(ScriptCB_getlocalizestr("ifs.SpawnDisplay.Spawn"))
			IFText_fnSetUString(ok, ScriptCB_tounicode("\157 " .. word))
		end
		AnimationMgr_ClearAnimations(this.Info.SideModel0)
		AnimationMgr_ClearAnimations(this.Info.SideModel1)
		ifs_pc_spawnselect_animateicons(this.activeSide or 0)
	end,

	Input_Back = function(this)
							 end,
	Input_GeneralLeft = function(this,bFromAI)
	end,
	Input_GeneralRight = function(this,bFromAI)
	end,
	Input_GeneralUp = function(this,bFromAI)
	end,
	Input_GeneralDown = function(this,bFromAI)
	end,

	Update = function(this,fDt)

 		gIFShellScreenTemplate_fnUpdate(this,fDt)

 		if(this.IconModelFastMode and not this.Info.SideModel0.bAnimActive) then
			IFModel_fnSetOmegaY(this.Info.SideModel0,-0.3)
			IFModel_fnSetOmegaY(this.Info.SideModel1,-0.3)
			this.IconModelFastMode = nil
		end
	end,

}

function ifs_pc_SpawnSelect_fnInit()
	ifs_pc_SpawnSelect_fnBuildScreen(ifs_pc_SpawnSelect, 0)
	AddIFScreen(ifs_pc_SpawnSelect,"ifs_pc_SpawnSelect")

	ifs_pc_SpawnSelect_fnBuildScreen = nil
	ifs_pc_SpawnSelect_fnInit = nil
end
