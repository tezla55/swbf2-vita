
ifs_difficulty = NewIFShellScreen {
	nologo = 1,

	movieIntro      = nil,
	movieBackground = nil,
	bAcceptIsSelect = 1,

	buttons = NewIFContainer {
		ScreenRelativeX = 0.5,
		ScreenRelativeY = gDefaultButtonScreenRelativeY,
	},

	Enter = function(this, bFwd)
		gIFShellScreenTemplate_fnEnter(this, bFwd)

		this.CurButton = ShowHideVerticalButtons(this.buttons,ifs_difficulty_vbutton_layout)
		this.CurButton = string.format("%d",ScriptCB_GetDifficulty())
		SetCurButton(this.CurButton)

	end,

	Exit = function(this, bFwd)

		if((not bFwd) and this.LogoutOnCancel) then
			print("ifs_difficulty.Exit LogoutOnCancel")
			ScriptCB_Logout()
		end
		this.LogoutOnCancel = nil
	end,

	Input_Accept = function(this)

		if(gShellScreen_fnDefaultInputAccept(this)) then
			return
		end

		if(this.CurButton) then
			ScriptCB_SetDifficulty(this.CurButton, true)
			this.fnDone()
		end
	end,
}

ifs_difficulty_vbutton_layout = {
	xWidth = 460,
	width = 460,

	ySpacing = 5,
	font = gMenuButtonFont,
	buttonlist = {

		{ tag = "2", string = "ifs.difficulty.medium", },
		{ tag = "3", string = "ifs.difficulty.hard", },
	},
	title = "ifs.difficulty.title",
}

function ifs_difficulty_fnBuildScreen(this)
	this.CurButton = AddVerticalButtons(this.buttons,ifs_difficulty_vbutton_layout)

end

ifs_difficulty_fnBuildScreen(ifs_difficulty)
ifs_difficulty_fnBuildScreen = nil

AddIFScreen(ifs_difficulty,"ifs_difficulty")