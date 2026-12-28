
ifs_campaign_result = NewIFShellScreen {
	nologo = 1,
	movieIntro      = nil,
	movieBackground = nil,
	bNohelptext_accept = 1,
	bNohelptext_back = 1,
	bNohelptext_backPC = 1,

	Enter = function(this, bFwd)
		gIFShellScreenTemplate_fnEnter(this, bFwd)

		if bFwd then
			if this.lost then

				ScriptCB_PushScreen("ifs_campaign_battle")
			else
				ifs_campaign_main:NextTurn()
			end
		end
	end,

	Exit = function(this, bFwd)
	end,

	Update = function(this, fDt)
		gIFShellScreenTemplate_fnUpdate(this, fDt)

	end,

	Input_Accept = function(this, joystick)

	end,

	Input_Misc = function(this, joystick)

	end,

	Input_Back = function(this, joystick)

	end,

}

ifs_freeform_AddCommonElements(ifs_campaign_result)
AddIFScreen(ifs_campaign_result,"ifs_campaign_result")