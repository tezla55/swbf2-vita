
ifs_freeform_fleet_cost = { [0] = 0, [1] = 100, [2] = 200, [3] = 300, [4] = 400, [5] = 500, [6] = 600, [7] = 700, [8] = 800, [9] = 900, [10] = 1000, [11] = 1100, [12] = 1200, [13] = 1300 }

ifs_fleet_entry_sound = "mtg_%s_fleet_select"
ifs_fleet_move_sound = "mtg_%s_fleet_move"
ifs_fleet_cancel_sound = "mtg_%s_fleet_cancel_move"
ifs_fleet_blocked_sound = "mtg_%s_fleet_cannot_move_us"
ifs_purchase_fleet_bought_fleet_sound = "mtg_%s_fleet_bought_us"
ifs_purchase_fleet_blocked_fleet_sound = "mtg_%s_fleet_cannot_build_us"
ifs_purchase_fleet_broke_fleet_sound = "mtg_%s_fleet_broke_us"

ifs_freeform_fleet = NewIFShellScreen {
    nologo = 1,
    movieIntro      = nil,
    movieBackground = nil,
    bNohelptext_accept = 1,
    bNohelptext_back = 1,
    bNohelptext_backPC = 1,

    GetSuggestedMove = function(this, team, planet)

        ifs_freeform_ai:CalculateWeights(team)

        local moveWeight = {}
        local totalWeight = 0
        local reference = ifs_freeform_ai.planetValue[planet]
        for _, destination in ipairs(ifs_freeform_main.planetDestination[planet]) do
            if ifs_freeform_main.planetFleet[destination] ~= team then
                local weight = math.pow(2, ifs_freeform_ai.planetValue[destination] - reference)
                moveWeight[destination] = weight
                totalWeight = totalWeight + weight
            end
        end

        local randomWeight = math.random() * totalWeight

        for move, weight in pairs(moveWeight) do

            randomWeight = randomWeight - weight

            if randomWeight <= 0 then

                return move
            end
        end

        return planet
    end,

    IsValidBuild = function(this, team, planet)
        return ifs_freeform_main.planetTeam[planet] == team
    end,

    BuildFleet = function(this, team, planet)
        if this:IsValidBuild(team, planet) and ifs_freeform_main:SpendResources(team, this.fleetCost) then
            ifs_freeform_main:CreateFleet(team, planet)
            this:UpdateFleetCost()
            return true
        end
    end,

    UpdateFleetCost = function(this)

        local fleets = 0
        for planet, fleet in pairs(ifs_freeform_main.planetFleet) do
            if fleet == ifs_freeform_main.playerTeam then
                fleets = fleets + 1
            end
        end
        this.fleetCost = ifs_freeform_fleet_cost[fleets]
    end,

    SelectFleet = function(this, team, planet)

        if ifs_freeform_main.planetFleet[planet] == team then

            this.fleetSelected = planet
            ifs_freeform_main.lastFleet[team] = planet

            ifs_freeform_main:SelectPlanet(this.info, planet)
            ifs_freeform_main.planetNext = this:GetSuggestedMove(team, planet)
            return true
        end
        return false
    end,

    DeselectFleet = function(this)
        this.fleetSelected = nil
    end,

    IsValidMove = function(this, team, start, next)

        local valid = false
        for _, destination in ipairs(ifs_freeform_main.planetDestination[start]) do
            if next == destination then
                valid = true
                break
            end
        end
        if not valid then
            return false
        end

        if ifs_freeform_main.planetFleet[next] == team then
            return false
        end

        return true
    end,

    AttemptMove = function(this, team, start, next)

        if not this:IsValidMove(team, start, next) then
            return false
        end

        ifs_freeform_main:MoveFleet(team, start, next)

        ifs_freeform_main:SelectPlanet(this.info, next)

        this.turnNumber = ifs_freeform_main.turnNumber
        this.planetStart = start
        this.planetNext = next

        if ifs_freeform_main.planetTeam[next] == 3 - team or
            ifs_freeform_main.planetFleet[next] == 0 then

            this.nextScreen = "ifs_freeform_battle"
        else

            this.nextScreen = "ifs_freeform_summary"
        end

        this.displayTimer = 1.0

        this:DeselectFleet()

        return true
    end,

    AttemptUndo = function(this, team)
        if not this.turnNumber or this.turnNumber ~= ifs_freeform_main.turnNumber then
            return false
        end

        ifs_freeform_main:MoveFleet(team, this.planetNext, this.planetStart)
        ifs_freeform_main:SelectPlanet(this.info, this.planetStart)

        this.turnNumber = nil
        this.planetStart = nil
        this.planetNext = nil

        return true
    end,

    UpdateAction = function(this)
        local team = ifs_freeform_main.playerTeam
        local selected = ifs_freeform_main.planetSelected
        local next = ifs_freeform_main.planetNext

        this.buildFleet = nil

        ifs_freeform_main:UpdatePlanetInfo(this.info)

        if this.fleetSelected then

            if ifs_freeform_main.planetNext ~= ifs_freeform_main.planetSelected then
                ifs_freeform_SetButtonVis(this, "accept", 1)
                ifs_freeform_SetButtonName(this, "accept", "ifs.freeform.fleet.move")
            else
                ifs_freeform_SetButtonVis(this, "accept", nil)
            end

            ifs_freeform_SetButtonVis(this, "back", 1)
            ifs_freeform_SetButtonName(this, "back", "ifs.freeform.fleet.deselect" )

            if ifs_freeform_main.planetTeam[next] then
                IFObj_fnSetVis(this.info, true)
                IFObj_fnSetVis(this.info.caption, true)
                IFText_fnSetString(this.info.caption, "planetname." .. next)
                IFObj_fnSetColor(this.info.caption, ifs_freeform_main:GetTeamColor(ifs_freeform_main.planetTeam[next]))
                IFObj_fnSetAlpha(this.info.caption, gTitleTextAlpha)
            else
                IFObj_fnSetVis(this.info, false)
                IFObj_fnSetVis(this.info.caption, false)
            end

            IFObj_fnSetVis(this.info.subcaption, nil)
        else

            if ifs_freeform_main.planetFleet[selected] == team then
                ifs_freeform_SetButtonVis(this, "accept", 1)
                if ifs_freeform_main.planetTeam[selected] then
                    IFObj_fnSetVis(this.info, true)
                    IFObj_fnSetVis(this.info.caption, true)
                    IFObj_fnSetVis(this.info.subcaption, false)
                    IFObj_fnSetColor(this.info.caption, ifs_freeform_main:GetTeamColor(ifs_freeform_main.planetTeam[selected]))
                    IFObj_fnSetAlpha(this.info.caption, gTitleTextAlpha)
                    IFText_fnSetString(this.info.caption, "planetname." .. selected)
                else
                    IFObj_fnSetVis(this.info, false)
                    IFObj_fnSetVis(this.info.caption, false)
                    IFObj_fnSetVis(this.info.subcaption, false)
                end
                ifs_freeform_SetButtonName(this, "accept", "ifs.freeform.fleet.select")

            elseif this:IsValidBuild(team, selected) then

                IFObj_fnSetVis(this.info, true)
                IFObj_fnSetVis(this.info.caption, true)
                IFObj_fnSetVis(this.info.subcaption, true)
                ifs_freeform_SetButtonVis(this, "accept", 1)

                IFText_fnSetUString(this.info.caption,
                    ScriptCB_usprintf("ifs.freeform.fleet.build",
                        ScriptCB_getlocalizestr("planetname." .. selected)
                    )
                )
                IFText_fnSetUString(this.info.subcaption,
                    ScriptCB_usprintf("ifs.freeform.credits", ScriptCB_tounicode(this.fleetCost))
                )

                IFText_fnSetString(this.info.text, "ifs.freeform.fleet.desc")

                ifs_freeform_SetButtonName(this, "accept", "ifs.freeform.purchase.navy.fleet")

				local enough = ifs_freeform_main:EnoughResources(team, this.fleetCost)
				local r, g, b = ifs_freeform_main:GetCreditsColor(enough)
				local a = gTitleTextAlpha
				local accept_a = enough and 1.0 or 0.3
                IFObj_fnSetColor(this.info.caption, r, g, b)
                IFObj_fnSetAlpha(this.info.caption, a)
                IFObj_fnSetColor(this.info.subcaption, r, g, b)
                IFObj_fnSetAlpha(this.info.subcaption, a)
                IFObj_fnSetAlpha(this.action.accept, accept_a)
				this.buildFleet = enough
            else

                ifs_freeform_SetButtonVis(this, "accept", nil)
                if ifs_freeform_main.planetTeam[selected] then
                    IFObj_fnSetVis(this.info, true)
                    IFObj_fnSetVis(this.info.caption, true)
                    IFObj_fnSetColor(this.info.caption, ifs_freeform_main:GetTeamColor(ifs_freeform_main.planetTeam[selected]))
                    IFObj_fnSetAlpha(this.info.caption, gTitleTextAlpha)
                    IFText_fnSetString(this.info.caption, "planetname." .. selected)
                else
                    IFObj_fnSetVis(this.info, false)
                    IFObj_fnSetVis(this.info.caption, false)
                end
                IFObj_fnSetVis(this.info.subcaption, false)
            end

            ifs_freeform_SetButtonVis(this, "back", nil)
        end

        ifs_freeform_SetButtonName(this, "misc", "ifs.freeform.skip")
    end,

    Enter = function(this, bFwd)
        gIFShellScreenTemplate_fnEnter(this, bFwd)

        ifs_freeform_main:PlayVoice(string.format(ifs_fleet_entry_sound, ifs_freeform_main.playerSide))

        local team = ifs_freeform_main.playerTeam

        local didUndo = false
        if not bFwd then

            didUndo = this:AttemptUndo(team)
        elseif not this.turnNumber or this.turnNumber ~= ifs_freeform_main.turnNumber then
            this.fleetSelected = nil
            this.turnNumber = nil
            this.planetStart = nil
            this.planetNext = nil
        end

        IFText_fnSetString(this.title.text, "ifs.freeform.navigation.move")

        if bFwd or didUndo then

            if not ifs_freeform_main.lastFleet[team] then

                local selected = ifs_freeform_main.planetSelected
                if selected and ifs_freeform_main.planetFleet[selected] == team then

                    ifs_freeform_main.lastFleet[team] = selected
                else

                    for planet, fleet in pairs(ifs_freeform_main.fleetPtr[team]) do
                        ifs_freeform_main.lastFleet[team] = planet
                        break
                    end
                end
            end

            this:SelectFleet(team, ifs_freeform_main.lastFleet[team])
        elseif not this.fleetSelected then

            ifs_freeform_main.planetNext = ifs_freeform_main.planetSelected
        end

        IFObj_fnSetVis(this.info.caption, 1)
        IFText_fnSetString(this.info.caption, "ifs.freeform.purchase.navy.fleetname")

        if (gPlatformStr == "PC") then
            ifelem_tabmanager_SelectTabGroup(this, true)
            ifelem_tabmanager_SetSelected(this, ifs_freeform_tab_layout, "_tab_fleet")
            ifelem_tabmanager_SetDimmed(this, ifs_freeform_tab_layout, "_tab_bonus", not ifs_freeform_purchase_tech:CanEnter())
            ifelem_tabmanager_SetDimmed(this, ifs_freeform_tab_layout, "_tab_units", not ifs_freeform_purchase_unit:CanEnter())
        else
            IFText_fnSetString(this.tableft.text, "ifs.freeform.navigation.bonus")
            IFObj_fnSetVis(this.tableft, ifs_freeform_purchase_tech:CanEnter() and 1 or nil)
            IFText_fnSetString(this.tabright.text, "ifs.freeform.navigation.units")
            IFObj_fnSetVis(this.tabright, ifs_freeform_purchase_unit:CanEnter() and 1 or nil)
        end

        ifs_freeform_main:UpdatePlayerText(this.player)

        this:UpdateFleetCost()
        this:UpdateAction()

        this.zoomLevel = 1

		if (gPlatformStr == "PC") then

			this.scrollX = 0
			this.scrollZ = 0

			this.scrollMinX = 0
			this.scrollMinZ = 0
			this.scrollMaxX = 0
			this.scrollMaxZ = 0
			for planet, _ in pairs(ifs_freeform_main.planetDestination) do
				local x, y, z = GetWorldPosition(planet)
				if this.scrollMinX > x then this.scrollMinX = x end
				if this.scrollMaxX < x then this.scrollMaxX = x end
				if this.scrollMinZ > z then this.scrollMinZ = z end
				if this.scrollMaxZ < z then this.scrollMaxZ = z end
			end
		end

		ifs_freeform_main:SetZoom(this.zoomLevel)

		ifs_freeform_main:PromptSave()

		this.lastDoubleClickTime = nil
		this.bDoubleClicked = nil
    end,

    Exit = function(this, bFwd)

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
		elseif iKey == -59 then

			this.CurButton = "_help"
			this:Input_Accept(-1)
		elseif iKey == 9 then

			ScriptCB_SetIFScreen("ifs_freeform_purchase_tech")
		elseif iKey == 45 or iKey == 95 then

			this:Input_LTrigger2()
		elseif iKey == 43 or iKey == 61 then

			this:Input_RTrigger2()
		end
	end,

	Input_DPadUp = function(this, joystick)
		this:Input_RTrigger2(joystick)
	end,

	Input_DPadDown = function(this, joystick)
		this:Input_LTrigger2(joystick)
	end,

    Input_LTrigger2 = function(this, joystick)
        if this.zoomLevel > 0 then

            this.zoomLevel = this.zoomLevel - 1
            ifs_freeform_main:SetZoom(this.zoomLevel)

        end
    end,

    Input_RTrigger2 = function(this, joystick)
        if this.zoomLevel < 1 then

            this.zoomLevel = this.zoomLevel + 1
            ifs_freeform_main:SetZoom(this.zoomLevel)
            ScriptCB_SndPlaySound("meta_zoom_in");
        else

            ScriptCB_PushScreen("ifs_freeform_focus")
            ScriptCB_SndPlaySound("meta_zoom_in");
        end
    end,

    Input_Accept = function(this, joystick)
        if(gPlatformStr == "PC") then
            if ifelem_tabmanager_HandleInputAccept(this, ifs_freeform_tab_layout) then
                return
            end

            if( this.CurButton == "_accept" ) then

            elseif( this.CurButton == "_back" ) then

                this:Input_Back(joystick)
                return
            elseif( this.CurButton == "_help" ) then

				this:Input_Misc2(joystick)
				return
            elseif( this.CurButton == "_next" ) then
				if not this.displayTimer then

	                ScriptCB_PushScreen("ifs_freeform_summary")
	            end
                return
            else
                print ("Click", this.planetRollover)

                if not this.planetRollover then
                    return
                end

                if this.fleetSelected then

                    if not this:IsValidMove(ifs_freeform_main.playerTeam, ifs_freeform_main.planetSelected, this.planetRollover) then

                        ifelm_shellscreen_fnPlaySound(this.errorSound)
                        return
                    end
                end

				if ifs_freeform_main.planetNext ~= this.planetRollover then

					ifs_freeform_main.planetNext = this.planetRollover

					this.bDoubleClicked = nil
					this.lastDoubleClickTime = nil
				end

				ifs_freeform_main:PlayVoice(string.format(ifs_planet_name_sound, ifs_freeform_main.playerSide, ifs_freeform_main.planetNext))

				if not this.fleetSelected and ifs_freeform_main.planetSelected ~= ifs_freeform_main.planetNext then
					this:UpdateAction()
					return
				end

				if( this.lastDoubleClickTime and ScriptCB_GetMissionTime()<this.lastDoubleClickTime+0.4 ) then
					this.bDoubleClicked = 1
				else
					this.lastDoubleClickTime = ScriptCB_GetMissionTime()
				end
				if( this.bDoubleClicked == 1 ) then
					this.bDoubleClicked = nil

					this.CurButton = "_accept"
				end
            end
        end

        if(gShellScreen_fnDefaultInputAccept(this)) then
            return
        end

        if this.displayTimer then
            this.displayTimer = 0.0
            return
        end

        ifelm_shellscreen_fnPlaySound(this.acceptSound)

        local team = ifs_freeform_main.playerTeam

        local start = ifs_freeform_main.planetSelected

        if this.fleetSelected then
            if gPlatformStr ~= "PC" or this.CurButton == "_accept" then

                local next = ifs_freeform_main.planetNext

                if not this:AttemptMove(team, start, next) then

                    ifs_freeform_main:PlayVoice(string.format(ifs_fleet_blocked_sound, ifs_freeform_main.playerSide))
                end
            end

        elseif this:SelectFleet(team, start) then
            ifs_freeform_main:PlayVoice(string.format(ifs_fleet_move_sound, ifs_freeform_main.playerSide))

        elseif this:IsValidBuild(team, start) then
            if gPlatformStr ~= "PC" or this.CurButton == "_accept" then
                if this:BuildFleet(team, start) then
                    ifs_freeform_main:PlayVoice(string.format(ifs_purchase_fleet_bought_fleet_sound, ifs_freeform_main.playerSide))
                else
                    ifs_freeform_main:PlayVoice(string.format(ifs_purchase_fleet_broke_fleet_sound, ifs_freeform_main.playerSide))
                end
            end
        else
            ifelm_shellscreen_fnPlaySound(this.cancelSound)
        end

        ifs_freeform_main:UpdatePlayerText(this.player)
        this:UpdateAction()
    end,

    Input_Back = function(this, joystick)
        if this.fleetSelected then
            this.fleetSelected = nil
            ifelm_shellscreen_fnPlaySound(this.cancelSound)
            ifs_freeform_main.lastFleet[ifs_freeform_main.playerTeam] = nil
            ifs_freeform_main.planetNext = ifs_freeform_main.planetSelected
            ifs_freeform_main:PlayVoice(string.format(ifs_fleet_cancel_sound, ifs_freeform_main.playerSide))
	        this:UpdateAction()
        elseif this.displayTimer then
            this.displayTimer = nil
            this:AttemptUndo(ifs_freeform_main.playerTeam)
        end
        this:UpdateAction()
    end,

    Input_Misc = function(this, joystick)
        if(gPlatformStr ~= "PC") then

			if this.displayTimer then
				return
			end
            ifelm_shellscreen_fnPlaySound(this.acceptSound)
            ScriptCB_PushScreen("ifs_freeform_summary")
        else

            this:Input_Back(joystick)
        end
    end,

    Input_Misc2 = function(this, joystick)
        if this.displayTimer then
            return
        end

        Popup_Tutorial.textList = {
            "ifs.freeform.tutorial.1",
            "ifs.freeform.tutorial.2",
            "ifs.freeform.tutorial.3",
            "ifs.freeform.tutorial.4",
            "ifs.freeform.tutorial.5",
            "ifs.freeform.tutorial.6",
            "ifs.freeform.tutorial.7"
            }
        Popup_Tutorial:fnActivate(1)
    end,

    Input_LTrigger = function(this, joystick)
        if this.displayTimer then
            return
        end
		if(gPlatformStr == "PC") then
			return
		end
        if ifs_freeform_purchase_tech:CanEnter() then

            ifelm_shellscreen_fnPlaySound(this.acceptSound)
            ScriptCB_PushScreen("ifs_freeform_purchase_tech")
        end
    end,

    Input_RTrigger = function(this, joystick)
        if this.displayTimer then
            return
        end
		if(gPlatformStr == "PC") then
			return
		end
        if ifs_freeform_purchase_unit:CanEnter() then

            ifelm_shellscreen_fnPlaySound(this.acceptSound)
            ScriptCB_PushScreen("ifs_freeform_purchase_unit")
        end
    end,

    Input_Start = function(this, joystick)
        if this.displayTimer then
            return
        end

        ScriptCB_PushScreen("ifs_freeform_menu")
    end,

    HandleMouse = function(this, x, y)
        gIFShellScreenTemplate_fnHandleMouse(this, x, y)

        if this.displayTimer then
            return
        end

        this.planetRollover = nil
        for planet, _ in pairs(ifs_freeform_main.planetDestination) do
            local x1, y1 = GetScreenPosition(planet)
            local dx = x1 - x
            local dy = y1 - y
            if dx*dx+dy*dy<400 then
                this.planetRollover = planet
            end
        end

        local screen_w, screen_h, v, widescreen = ScriptCB_GetScreenInfo()
        if x <= 0 then
			this.scrollX = -1
		elseif x >= screen_w * widescreen - 1 then
			this.scrollX = 1
		else
			this.scrollX = 0
		end
        if y <= 0 then
			this.scrollZ = -1
		elseif y >= screen_h - 1 then
			this.scrollZ = 1
		else
			this.scrollZ = 0
		end
    end,

    Update = function(this, fDt)
        gIFShellScreenTemplate_fnUpdate(this, fDt)

        ifs_freeform_main:UpdateZoom()

        if this.displayTimer then

            this.displayTimer = this.displayTimer - fDt

            if this.displayTimer <= 0 then

                ScriptCB_PushScreen(this.nextScreen)
                this.displayTimer = nil
                this.nextScreen = nil
            end
        else

            local planetOld = ifs_freeform_main.planetNext

            if(not ScriptCB_IsPopupOpen()) then
                if (gPlatformStr ~= "PC") then

					if this.fleetSelected then
						ifs_freeform_main.movePressed = nil
					end

                    ifs_freeform_main:UpdateNextPlanet()

                elseif this.scrollX ~= 0 or this.scrollZ ~= 0 then
					local x, y, z = GetMapCameraPosition()
					x = x + this.scrollX * 100 * fDt
					z = z + this.scrollZ * 100 * fDt
					if x < this.scrollMinX then x = this.scrollMinX end
					if x > this.scrollMaxX then x = this.scrollMaxX end
					if z < this.scrollMinZ then z = this.scrollMinZ end
					if z > this.scrollMaxZ then z = this.scrollMaxZ end
					SetMapCameraPosition(x, y, z)
                    SnapMapCamera()
                end
            end

            local next = ifs_freeform_main.planetNext

            if next ~= planetOld and ifs_freeform_main.planetTeam[next] and ifs_freeform_main.planetTeam[next] > 0 then

                ifs_freeform_main:PlayVoice(string.format(ifs_planet_name_sound, ifs_freeform_main.playerSide, next))
            end

            if not this.fleetSelected then

                ifs_freeform_main:SelectPlanet(this.info, next)
                this:UpdateAction()
            end

            local playerTeam = ifs_freeform_main.playerTeam
            local start = ifs_freeform_main.planetSelected

            if this.fleetSelected then

                if next ~= start then

                    ifs_freeform_main:DrawFleetIcon(next, playerTeam, true, true)
                end

            else

                if this.buildFleet then
                    ifs_freeform_main:DrawFleetIcon(start, playerTeam, true, true)
                end

            end

            if ifs_freeform_main.planetNext ~= planetOld then
                ifelm_shellscreen_fnPlaySound(this.selectSound)
                this:UpdateAction()
            end
        end

        local playerTeam = ifs_freeform_main.playerTeam

        if this.planetRollover then
            ifs_freeform_main:DrawRolloverIcon(this.planetRollover)
        end

        ifs_freeform_main:DrawLanes()

        ifs_freeform_main:DrawPlanetIcons()

        ifs_freeform_main:DrawFleetIcons(this.fleetSelected, playerTeam)
    end
}

ifs_freeform_AddCommonElements(ifs_freeform_fleet)
ifs_freeform_AddTabElements(ifs_freeform_fleet)
AddIFScreen(ifs_freeform_fleet,"ifs_freeform_fleet")
