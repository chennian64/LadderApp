using System.Drawing;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{5BA28864-E061-472b-86EB-6E056F990F09}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_empty_box.htm")]
[AssociatedOnlineHelpTopic("core.nwleditor.fbdld.chm::/insert_empty_box.htm")]
public class InsertEmptyFBDBoxCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertemptybox" };

	public string Description => Strings.InsertBoxEmptyCommand_Description;

	public override string Name => Strings.InsertBoxEmptyCommand_Name;

	public override Pos OptionalPositionArgument
	{
		get
		{
			//IL_0012: Unknown result type (might be due to invalid IL or missing references)
			NWLEditor focusedNWLEditor = Common.FocusedNWLEditor;
			if (focusedNWLEditor != null && !focusedNWLEditor.IsOnline && (int)base.Mode == 0)
			{
				GfxCell focusedCell = focusedNWLEditor.FocusedCell;
				if (focusedCell is NWLNavigationConnectorCell)
				{
					return (focusedCell as NWLNavigationConnectorCell).Position;
				}
			}
			return Pos.Left;
		}
	}

	public override Icon SmallIcon => Icons.NWLBoxEmptySmall;

	public override bool Enabled
	{
		get
		{
			//IL_0009: Unknown result type (might be due to invalid IL or missing references)
			//IL_000e: Unknown result type (might be due to invalid IL or missing references)
			//IL_000f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0012: Unknown result type (might be due to invalid IL or missing references)
			//IL_0014: Invalid comparison between Unknown and I4
			if (base.Enabled)
			{
				NWLDisplayMode mode = base.Mode;
				if (((int)mode == 0 || (int)mode == 1) && ((_cell is NWLNetworkCell && (((NWLNetworkCell)_cell).HiddenInsertion & Pos.End) == 0) || (_cell is NWLContactCell && !((NWLContactCell)_cell).NoDropBoxes) || (_cell is AbstractNWLConnectorCell && ((AbstractNWLConnectorCell)_cell).AcceptsBox)))
				{
					return true;
				}
			}
			return false;
		}
	}

	public string[] BatchCommand => BATCH_COMMAND;

	public override string[] CreateBatchArguments()
	{
		NWLEditor focusedNWLEditor = Common.FocusedNWLEditor;
		if (focusedNWLEditor != null)
		{
			LList<string> lList = new LList<string>();
			lList.Add("???");
			lList.Add("???");
			lList.Add("2");
			lList.Add(OptionalPositionArgument.ToString());
			return focusedNWLEditor.GetSelectionAsArgument(lList);
		}
		return null;
	}

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.InsertBox(arguments);
	}
}
