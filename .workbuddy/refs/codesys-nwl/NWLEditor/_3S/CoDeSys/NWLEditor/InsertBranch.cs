using System.Drawing;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{D56FEFD5-F979-4f09-8D4E-51F1B6ECB70A}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_branch.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Insert_Branch.htm")]
public class InsertBranch : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertbranch" };

	public string Description => Strings.InsertBranchCommand_Description;

	public override string Name => Strings.InsertBranchCommand_Name;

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
				if (focusedCell is NWLBraceConnectorCell && !(focusedCell as NWLBraceConnectorCell).Input)
				{
					return Pos.Right;
				}
			}
			return Pos.Left;
		}
	}

	public override Icon SmallIcon => Icons.NWLBranchSmall;

	public override bool Enabled
	{
		get
		{
			//IL_006e: Unknown result type (might be due to invalid IL or missing references)
			if (base.Enabled)
			{
				if (_cell != null && _cell.TopLevelParent is NWLNetworkCell && (_cell.TopLevelParent as NWLNetworkCell).ReadOnly)
				{
					return false;
				}
				if (_cell is AbstractNWLConnectorCell { AcceptsBranch: not false } abstractNWLConnectorCell && ((abstractNWLConnectorCell is NWLBoxConnectorCell && !abstractNWLConnectorCell.Input) || (abstractNWLConnectorCell is NWLMainConnectorCell && (int)base.Mode == 0) || (abstractNWLConnectorCell is NWLOperandConnectorCell && !abstractNWLConnectorCell.Input) || abstractNWLConnectorCell is NWLDropTargetConnectorCell || abstractNWLConnectorCell is NWLBraceConnectorCell || abstractNWLConnectorCell is NWLTerminatorConnectorCell))
				{
					return true;
				}
				if (_cell is NWLContactCell { Coil: false, AllowSplit: not false })
				{
					return true;
				}
			}
			return false;
		}
	}

	public string[] BatchCommand => BATCH_COMMAND;

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.InsertDemux(arguments);
	}
}
