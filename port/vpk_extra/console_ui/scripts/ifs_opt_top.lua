
ifs_opt_top_vbutton_layout = {

    ySpacing  = 5,
    width = 360,
    font = gMenuButtonFont,
    buttonlist = {
        { tag = "general", string = "ifs.GameOpt.title", },
        { tag = "pcvideo", string = "ifs.VideoOpt.title", },
        { tag = "sound", string = "ifs.SoundOpt.title", },
        { tag = "cveh", string = "ifs.controls.Vehicle_Unit", },
        { tag = "pccontrols", string = "ifs.GameOpt.pc_optionstitle", },
        { tag = "online", string = "ifs.onlineopt.title", },
        { tag = "language", string = "ifs.GameOpt.title", },

        { tag = "unlock", string = "ifs.unlock.title", },
        { tag = "credits", string = "ifs.credits.title", },
        { tag = "viewstats", string = "ifs.stats.careerstatstitle", },
        { tag = "fonttest", string = "Font Test", },
    },
    title = "ifs.Main.options",

}

function ifs_opt_top_StartSaveProfile()

    ifs_saveop.doOp = "SaveProfile"
    ifs_saveop.OnSuccess = ifs_opt_top_SaveProfileSuccess
    ifs_saveop.OnCancel = ifs_opt_top_SaveProfileCancel
    local iProfileIdx = 1 + ScriptCB_GetPrimaryController()
    ifs_saveop.saveName = ScriptCB_GetProfileName(iProfileIdx)
    ifs_saveop.saveProfileNum = iProfileIdx
    ifs_movietrans_PushScreen(ifs_saveop)
end

function ifs_opt_top_SaveProfileSuccess()

    local this = ifs_opt_top

    ScriptCB_PopScreen()

    ScriptCB_PopScreen()
end

function ifs_opt_top_SaveProfileCancel()

    local this = ifs_opt_top

    ScriptCB_PopScreen()

    ScriptCB_PopScreen()
end

ifs_opt_top = NewIFShellScreen {
	nologo = 1,
	bAcceptIsSelect = 1,
	movieIntro      = nil,

	bDimBackdrop = 1,

    buttons = NewIFContainer {
        ScreenRelativeX = 0.5,
        ScreenRelativeY = gDefaultButtonScreenRelativeY,
    },

    Enter = function(this, bFwd)
        gIFShellScreenTemplate_fnEnter(this, bFwd)

        if(bFwd) then

					local bShellActive = ScriptCB_GetShellActive()
            this.buttons.pcvideo.hidden = 1
            this.buttons.pccontrols.hidden = (gPlatformStr ~= "PC")
            this.buttons.cveh.hidden = (gPlatformStr == "PC")
            this.buttons.unlock.hidden = 1
            this.buttons.credits.hidden = not bShellActive
            this.buttons.fonttest.hidden = not bShellActive or gFinalBuild
            this.buttons.viewstats.hidden = not bShellActive
            this.buttons.language.hidden = not (bShellActive and r0c_opt_language)
            if r0cs.T then IFText_fnSetUString(this.buttons.language.label, ScriptCB_tounicode(r0cs.T("Language"))) end

            if(ScriptCB_PausingIsPrimary) then
                this.buttons.sound.hidden = not ScriptCB_PausingIsPrimary()
            else
                this.buttons.sound.hidden = (ScriptCB_GetPausingViewport() ~= 0)
            end
            if(gDemoBuild) then
                this.buttons.unlock.bDimmed = 1
                this.buttons.online.bDimmed = 1
            end

            this.CurButton = ShowHideVerticalButtons(this.buttons,ifs_opt_top_vbutton_layout)
            SetCurButton(this.CurButton)
        end
    end,

    Input_Accept = function(this)

        if(gShellScreen_fnDefaultInputAccept(this)) then
            return
        end

        ifelm_shellscreen_fnPlaySound(this.acceptSound)

        if(this.CurButton == "cveh") then
            ifs_opt_controller.bFlyerMode = nil
            if( gPlatformStr == "PC" ) then
                ifs_movietrans_PushScreen(ifs_opt_pccontrols)
            else
                ifs_movietrans_PushScreen(ifs_opt_contmode)
            end
        elseif (this.CurButton == "cfly") then
            ifs_opt_controller.bFlyerMode = 1
            if( gPlatformStr == "PC" ) then
                ifs_movietrans_PushScreen(ifs_opt_pccontrols)
            else
                ifs_movietrans_PushScreen(ifs_opt_contmode)
            end

        elseif (this.CurButton == "pccontrols") then
            ifs_movietrans_PushScreen(ifs_opt_pccontrols)
        elseif (this.CurButton == "pcvideo") then
            ifs_movietrans_PushScreen(ifs_opt_pcvideo)

        elseif (this.CurButton == "general") then
            ifs_movietrans_PushScreen(ifs_opt_general)
        elseif (this.CurButton == "sound") then
            ifs_movietrans_PushScreen(ifs_opt_sound)
        elseif (this.CurButton == "online") then
            ifs_movietrans_PushScreen(ifs_opt_mp)
        elseif (this.CurButton == "language") then
            ifs_movietrans_PushScreen(r0c_opt_language)
        elseif (this.CurButton == "unlock") then
            ifs_movietrans_PushScreen(ifs_unlockables)
        elseif (this.CurButton == "credits") then
            ifs_movietrans_PushScreen(ifs_credits)
        elseif (this.CurButton == "fonttest") then
            ifs_movietrans_PushScreen(ifs_fonttest)
        elseif (this.CurButton == "viewstats") then
            ifs_movietrans_PushScreen(ifs_careerstats)
        end
    end,

    Input_Back = function(this)

        local bCanSave = (gPlatformStr == "PC") or ScriptCB_GetShellActive()

        if(bCanSave and ScriptCB_IsCurProfileDirty()) then

            ifs_opt_top_StartSaveProfile()
        else

            ScriptCB_PopScreen()
        end

    end,

}

function ifs_opt_top_fnBuildScreen(this)
    local w
    local h
    w,h = ScriptCB_GetSafeScreenInfo()

	if(ScriptCB_GetShellActive() and (gPlatformStr ~= "PC")) then
		ifs_opt_top_vbutton_layout.bLeftJustifyButtons = 1
	end

	this.CurButton = AddVerticalButtons(this.buttons,ifs_opt_top_vbutton_layout)
end

ifs_opt_top_fnBuildScreen(ifs_opt_top)
ifs_opt_top_fnBuildScreen = nil

AddIFScreen(ifs_opt_top,"ifs_opt_top")
ifs_opt_top = DoPostDelete(ifs_opt_top)
