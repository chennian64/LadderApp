using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{97FF5A07-94E9-4e01-B9F1-B40929FB83AD}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_set_output_connection.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Set_output_connection.htm")]
public class SetFBDOutputCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "setoutput" };

	public string Description => Strings.SetOutputCommand_Description;

	public override string Name => Strings.SetOutputCommand_Name;

	public override Icon SmallIcon => Icons.NWLSetOutputSmall;

	public override bool Enabled
	{
		get
		{
			if (base.Enabled && _cell is NWLBoxConnectorCell)
			{
				return ((NWLBoxConnectorCell)_cell).AllowSetOutput;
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
		if ((int)base.Mode != 2 && (!bContextMenu || Common.FocusedNWLEditor != null))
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
		editor.SetOutput(arguments);
	}
}
