
local ifs_freeform_battle_card_spacing = 6.0
local ifs_freeform_battle_card_x_offset = 0
local ifs_freeform_battle_card_y = 0
local ifs_freeform_battle_card_z = -25

ifs_battle_card_enter_sound = "mtg_%s_bonus_select_play"
ifs_battle_card_cannot_sound = "mtg_%s_bonus_cannot_play"
ifs_battle_card_play_us_sound = "mtg_%s_bonus_played_%s_us"
ifs_battle_card_play_them_sound = "mtg_%s_bonus_played_%s_them"

ifs_freeform_battle_card = NewIFShellScreen {
	nologo = 1,
	movieIntro      = nil,
	movieBackground = nil,
	bNohelptext_accept = 1,
	bNohelptext_back = 1,
	bNohelptext_backPC = 1,

	Enter = function(this, bFwd)
		gIFShellScreenTemplate_fnEnter(this, bFwd)

		this.PrevButton = nil

		local team = ifs_freeform_main.playerTeam

		ifs_freeform_SetButtonVis( this, "back", nil )
		ifs_freeform_SetButtonVis( this, "help", nil )
		ifs_freeform_SetButtonName( this, "misc", "ifs.freeform.skipbonus")
		ifs_freeform_SetButtonVis( this, "misc", ifs_freeform_main.joystick )
		ifs_freeform_SetButtonName( this, "accept", "ifs.freeform.pickbonus")
		ifs_freeform_SetButtonVis( this, "accept", ifs_freeform_main.joystick )

		IFText_fnSetString(this.title.text, "ifs.freeform.usecard")

		this.useActive = { }
		local count = 0
		local active = nil
		for i, using in ipairs(ifs_purchase_tech_using[team]) do
			local item = this.useItems[i]
			item.slot = i
			item.using = using
			if using > 0 then
				local tech = ifs_purchase_tech_table[using]

				item.weight = 0
				for _, hint in ipairs(tech.hints) do
					if string.find(ifs_freeform_main.launchMission, hint[1]) then
						item.weight = hint[2]
						print(tech.name, item.weight)
						break
					end
				end

				item.name = tech.name
				item.bonus = tech.bonus
				count = count + 1
				this.useActive[count] = item
				IFModel_fnSetMsh(item, tech.mesh)
				IFObj_fnSetVis(item, 1)

				if not active and item.weight > 0 then
					active = count
				end
			else
				IFObj_fnSetVis(item, nil)
			end
		end

		for i, item in pairs(this.useActive) do
			IFModel_fnSetTranslation(item,
				ifs_freeform_battle_card_x_offset + (i - count * 0.5 - 0.5) * ifs_freeform_battle_card_spacing,
				ifs_freeform_battle_card_y, ifs_freeform_battle_card_z)
			IFObj_fnSetAlpha(item, item.weight > 0 and 0.5 or 0.125)
		end
		this.selected = nil

		if count > 0 then

			if ifs_freeform_main.joystick then

				this:SetSelected(active)
				ifs_freeform_SetButtonVis( this, "accept", this.selected )
				ifs_freeform_main:PlayVoice(string.format(ifs_battle_card_enter_sound, ifs_freeform_main.playerSide))
			else

				this.selected = nil
				local totalWeight = 2
				for i, item in ipairs(this.useActive) do
					totalWeight = totalWeight + item.weight
				end
				local randomWeight = math.random() * totalWeight
				print ("scaled weight:", totalWeight, randomWeight)
				for i, item in ipairs(this.useActive) do
					randomWeight = randomWeight - item.weight
					if randomWeight <= 0 then
						this:SetSelected(i)
						break
					end
				end

		 		ifelm_shellscreen_fnPlaySound(this.acceptSound)
	 			this:AcceptBonus()
			end
		else

			this:Next()
		end

		ifs_freeform_main:UpdatePlayerText(this.player)

		this:UpdateAction()
	end,

	Exit = function(this, bFwd)
	end,

	SetSelected = function(this, s)
		if this.selected ~= s then
 			ifelm_shellscreen_fnPlaySound(this.selectSound)
 			if this.selected then
				IFObj_fnSetAlpha(this.useActive[this.selected], 0.5)
			end
			this.selected = s
			if this.selected then
				IFObj_fnSetAlpha(this.useActive[this.selected], 1.0)
			end
			this:UpdateAction()
		end
	end,

	Next = function(this)
		if this.defending then

			this.defending = nil
			ifs_freeform_main:SetActiveTeam(3 - ifs_freeform_main.playerTeam)

			ScriptCB_SetSplitscreen(ifs_freeform_main.wasSplit)

			ifs_freeform_main:SaveState()

			ifs_freeform_main:SaveMissionSetup()

			if ifs_freeform_main.soakMode then

				ScriptCB_LaunchDemo(ifs_freeform_main.launchMission)
			else

				ScriptCB_EnterMission()
			end
		else

			this.defending = true
			ifs_freeform_main:SetActiveTeam(3 - ifs_freeform_main.playerTeam)

			ScriptCB_PushScreen("ifs_freeform_battle_card")
		end
	end,

	AcceptBonus = function(this)

		local item = this.useActive[this.selected]
		if item then

			ifs_freeform_main.activeBonus[ifs_freeform_main.playerTeam] = item.bonus
			ActivateBonus(ifs_freeform_main.playerTeam, "team_bonus_" .. item.bonus)
			ifs_freeform_main:PlayVoice(string.format(ifs_battle_card_play_us_sound, ifs_freeform_main.playerSide, item.bonus))

			ifs_purchase_tech_using[ifs_freeform_main.playerTeam][item.slot] = 0

			this.displayTimer = 3.0
		else

			this.displayTimer = 0.5
		end
	end,

	HandleMouse = function(this, x, y)
		gIFShellScreenTemplate_fnHandleMouse(this, x, y)

		this.rollover = ifs_freeform_battle_card_GetMouseUseItem( this, x, y )
		if this.rollover and this.useItems[this.rollover].weight <= 0 then
			this.rollover = nil
		end
	end,

	Input_KeyDown = function(this, iKey)
		if iKey == 8 then

			this.CurButton = "_back"
			this:Input_Accept(-1)
		elseif iKey == 10 or iKey == 13 then

			this.CurButton = "_accept"
			this:Input_Accept(-1)
		elseif iKey == 32 then

			this.CurButton = "_next"
			this:Input_Accept(-1)
		end
	end,

	Input_GeneralLeft = function(this, joystick)
		if not this.selected then
			return
		end
		if this.displayTimer then
			return
		end
		for s=this.selected-1,1,-1 do
			if this.useActive[s].weight > 0 then
				this:SetSelected(s)
				break
			end
		end
	end,

	Input_GeneralRight = function(this, joystick)
		if not this.selected then
			return
		end
		if this.displayTimer then
			return
		end
		for s=this.selected+1,table.getn(this.useActive),1 do
			if this.useActive[s].weight > 0 then
				this:SetSelected(s)
				break
			end
		end
	end,

	Input_Accept = function(this, joystick)
		if(gPlatformStr == "PC") then

			if( this.CurButton == "_accept" ) then

			elseif( this.CurButton == "_back" ) then

				return
			elseif( this.CurButton == "_next" ) then

				this:Next()
				return
			else
				if this.rollover then
					this:SetSelected(this.rollover)
				end
				return
			end
		end

		if(gShellScreen_fnDefaultInputAccept(this)) then
			return
		end

		if not this.selected then
			return
		end

 		ifelm_shellscreen_fnPlaySound(this.acceptSound)

		if this.displayTimer then

			this.displayTimer = 0.0
		else

			this:AcceptBonus()
		end
	end,

	Input_Back = function(this, joystick)

	end,

	Input_Misc = function(this, joystick)
		if(gPlatformStr ~= "PC") then
	 		ifelm_shellscreen_fnPlaySound(this.acceptSound)

			if this.displayTimer then

				this.displayTimer = 0.0
			else

	 			this.selected = nil
				this:AcceptBonus()
			end
		end
	end,

	Input_Start = function(this, joystick)
		if this.displayTimer then
			return
		end

		ScriptCB_PushScreen("ifs_freeform_menu")
	end,

	UpdateAction = function(this)
		local team = ifs_freeform_main.playerTeam
		local item = this.selected and this.useActive[this.selected]
		if item and item.using > 0 then
			IFObj_fnSetVis(this.info, true)
			IFObj_fnSetVis(this.info.caption, true)
			IFText_fnSetString(this.info.caption, string.format(ifs_purchase_tech_localize[true], item.name))
			IFObj_fnSetVis(this.info.text, true)
			IFText_fnSetString(this.info.text, string.format(ifs_purchase_tech_info_localize[true], item.name))
		else
			IFObj_fnSetVis(this.info, false)
			IFObj_fnSetVis(this.info.caption, false)
			IFObj_fnSetVis(this.info.text, false)
		end
	end,

	Update = function(this, fDt)
		gIFShellScreenTemplate_fnUpdate(this, fDt)

		if this.displayTimer then
			ifs_freeform_SetButtonVis( this, "misc", false )
			ifs_freeform_SetButtonVis( this, "accept", false )
			this.displayTimer = this.displayTimer - fDt
			if this.displayTimer < 0 then
				this.displayTimer = nil
				this:Next()
			end
		end
	end,
}

do
	local this = ifs_freeform_battle_card

	local sqrt2 = math.sqrt(2) / 2

	if gPlatformStr == "PS2" then
		this.bgModel = NewIFModel {
			ScreenRelativeX = 0.5,
			ScreenRelativeY = 0.5,
			ZPos = 255,
			model = "shell_cube",
			ColorR = 0, ColorG = 0, ColorB = 0,
			scale = 1.25,
			depth = 0.009,
			inert = 1,
		}
	else

		local w,h,v,widescreen = ScriptCB_GetScreenInfo()

		this.bgImage = NewIFImage {
			ScreenRelativeX = 0,
			ScreenRelativeY = 0,
			UseSafezone = 0,
			ZPos = 255,
			texture = "blank_icon",
			ColorR = 0, ColorG = 0, ColorB = 0, alpha = 0.75,
			localpos_l = 0,
			localpos_t = 0,
			localpos_r = w*widescreen,
			localpos_b = h,
			inert = 1,
		}
	end

	this.useItems = NewIFContainer {
		x = 0,
		y = 0,
		ScreenRelativeX = 0.5,
		ScreenRelativeY = 0,
		ZPos = 10,
	}

	for i, _ in ipairs(ifs_purchase_tech_using[1]) do
		this.useItems[i] = NewIFModel {
			depth = 0.010,
			lighting = 0,
			qs = sqrt2,
			qx = sqrt2,
			qy = 0,
			qz = 0,
			ColorR = 255,
			ColorG = 255,
			ColorB = 255,
		}
	end
end

function ifs_freeform_battle_card_GetMouseUseItem( this, x, y )

	local item_x = 341
	local item_y = 176
	local width =  120
	local height = 132
	local offset_x = 130

	local count = table.getn(this.useActive)
	for i, item in pairs(this.useActive) do
		local new_item_x = item_x + (i - count * 0.5 - 0.5) * offset_x

		if( ( x >= ( new_item_x - width ) ) and ( x <= ( new_item_x + width ) ) and
			( y >= ( item_y - height ) ) and ( y <= ( item_y + height ) ) ) then
			return i
		end
	end

	return nil
end

ifs_freeform_AddCommonElements(ifs_freeform_battle_card)
AddIFScreen(ifs_freeform_battle_card,"ifs_freeform_battle_card")
