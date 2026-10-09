using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{E52C8A1C-6CD3-4215-A65C-3CA0B0FCF8DC}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_update_parameters.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Update_parameters.htm")]
public class UpdateFBParams : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "updatefbparams" };

	public string Description => Strings.UpdateFBParamsCommand_Description;

	public override string Name => Strings.UpdateFBParamsCommand_Name;

	public override Icon SmallIcon => Icons.NWLUpdateParamSmall;

	public override bool Enabled
	{
		get
		{
			if (base.Enabled && _cell is NWLBoxCell)
			{
				return (_cell as NWLBoxCell).CanUpdate;
			}
			return false;
		}
	}

	public string[] BatchCommand => BATCH_COMMAND;

	public override bool IsVisible(bool bContextMenu)
	{
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Invalid comparison between Unknown and I4
		if (Common.NWLEditorInFront == null)
		{
			return base.IsVisible(bContextMenu);
		}
		if ((int)base.Mode != 2)
		{
			if (bContextMenu)
			{
				return Enabled;
			}
			return true;
		}
		return false;
	}

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.UpdateFBParams(arguments);
	}
}
