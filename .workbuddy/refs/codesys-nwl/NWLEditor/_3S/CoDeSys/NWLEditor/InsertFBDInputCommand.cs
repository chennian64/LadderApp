using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{971EEAC5-E8E6-45ae-8C70-1C657E4EF38B}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_input.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Insert_Input.htm")]
public class InsertFBDInputCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertinput" };

	public string Description => Strings.InsertInputCommand_Description;

	public override string Name
	{
		get
		{
			if (Common.FocusedNWLEditor != null && _cell is NWLBoxCell)
			{
				return Strings.InsertInputAppendCommand_Name;
			}
			return Strings.InsertInputCommand_Name;
		}
	}

	public override Icon SmallIcon => Icons.NWLInsertInputSmall;

	public override bool Enabled
	{
		get
		{
			if (base.Enabled)
			{
				NWLBoxCell nWLBoxCell = _cell as NWLBoxCell;
				NWLBoxConnectorCell nWLBoxConnectorCell = _cell as NWLBoxConnectorCell;
				if (nWLBoxCell != null)
				{
					return nWLBoxCell.Extensible;
				}
				if (nWLBoxConnectorCell != null)
				{
					return nWLBoxConnectorCell.AllowInputBefore;
				}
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
		editor.InsertInput(arguments);
	}
}
