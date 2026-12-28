
ifs_freeform_pickscenario_vbutton_layout = {

	xWidth = 400,
	width = 400,
	xSpacing = 10,
	ySpacing = 5,
	font = gMenuButtonFont,
	buttonlist = {
		{ tag = "load", string = "ifs.meta.load.btnload", },
		{ tag = "1", string = "ifs.meta.Configs.1", },
		{ tag = "2", string = "ifs.meta.Configs.2", },
		{ tag = "3", string = "ifs.meta.Configs.3", },
		{ tag = "4", string = "ifs.meta.Configs.4", },
		{ tag = "custom", string = "ifs.meta.Configs.custom", },
	},
	title = "ifs.meta.Configs.title",

}

ifs_freeform_pickscenario = NewIFShellScreen {
	movieIntro      = nil,
	movieBackground = "shell_sub_left",
	music           = "shell_soundtrack",
	bAcceptIsSelect = 1,

	buttons = NewIFContainer {
		ScreenRelativeX = 0.5,
		ScreenRelativeY = gDefaultButtonScreenRelativeY,
	},

	Input_Accept = function(this)

		if(gPlatformStr == "PC") then
   			if(ifelem_tabmanager_HandleInputAccept(this, gPCSinglePlayerTabsLayout)) then
   				return
   			end
		end

		if(gShellScreen_fnDefaultInputAccept(this)) then
			return
		end

 		ifelm_shellscreen_fnPlaySound(this.acceptSound)
 		if (this.CurButton == "load") then

			ifs_freeform_load.Mode = "Load"
			ifs_freeform_load.SkipPromptSave = 1
			ifs_saveop.saveProfileNum = ScriptCB_GetPrimaryController()
			ifs_movietrans_PushScreen(ifs_freeform_load)
		elseif (this.CurButton == "custom") then

			ifs_movietrans_PushScreen(ifs_freeform_customsetup)
		else

			ScriptCB_SetQuitPlayer(1)
			if (this.CurButton == "1") then

				ifs_freeform_start_all(ifs_freeform_main)
			elseif (this.CurButton == "2") then

				ifs_freeform_start_cis(ifs_freeform_main)
			elseif (this.CurButton == "3") then

				ifs_freeform_start_rep(ifs_freeform_main)
			elseif (this.CurButton == "4") then

				ifs_freeform_start_imp(ifs_freeform_main)
			end
			if( this.CurButton ~= nil ) then

				ifs_movietrans_PushScreen(ifs_freeform_main)
			end
		end
	end,

	Enter = function(this, bFwd)
		gIFShellScreenTemplate_fnEnter(this, bFwd)

		if(gPlatformStr == "PC") then
			ifelem_tabmanager_SetSelected(this, gPCSinglePlayerTabsLayout, "_tab_meta")
		end

		this.CurButton = ShowHideVerticalButtons(ifs_freeform_pickscenario.buttons,ifs_freeform_pickscenario_vbutton_layout)
		SetCurButton(this.CurButton)
	end,
}

function ifs_freeform_pickscenario_fnBuildScreen( this )
	if(gPlatformStr == "PC") then

		ifelem_tabmanager_Create(this, gPCSinglePlayerTabsLayout)
	end
end

ifs_freeform_pickscenario_fnBuildScreen( ifs_freeform_pickscenario )
ifs_freeform_pickscenario_fnBuildScreen = nil

ifs_freeform_pickscenario.CurButton = AddVerticalButtons(ifs_freeform_pickscenario.buttons,ifs_freeform_pickscenario_vbutton_layout)
AddIFScreen(ifs_freeform_pickscenario,"ifs_freeform_pickscenario")
