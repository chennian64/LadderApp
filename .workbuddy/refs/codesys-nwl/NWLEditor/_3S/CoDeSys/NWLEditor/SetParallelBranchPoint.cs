using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{8559F03A-8929-4CE9-8C8E-0289960B9342}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_set_branch_start_point.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Set_BranchPoint.htm")]
public class SetParallelBranchPoint : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "setbranchpoint" };

	public string Description => Strings.SetBranchPointCommand_Description;

	public override string Name
	{
		get
		{
			NWLEditor focusedNWLEditor = Common.FocusedNWLEditor;
			if (focusedNWLEditor != null)
			{
				if (focusedNWLEditor.BranchStartPoint == null)
				{
					return Strings.SetBranchStartPointCommand_Name;
				}
				return Strings.SetBranchEndPointCommand_Name;
			}
			return Strings.SetBranchPointCommand_Name;
		}
	}

	public override Icon SmallIcon
	{
		get
		{
			NWLEditor focusedNWLEditor = Common.FocusedNWLEditor;
			if (focusedNWLEditor != null)
			{
				if (focusedNWLEditor.BranchStartPoint == null)
				{
					return Icons.NWLBranchStartPointSmall;
				}
				return Icons.NWLBranchEndPointSmall;
			}
			return Icons.NWLBranchStartPointSmall;
		}
	}

	public override Pos OptionalPositionArgument => Pos.Down;

	public override bool Enabled
	{
		get
		{
			//IL_000a: Unknown result type (might be due to invalid IL or missing references)
			//IL_0023: Unknown result type (might be due to invalid IL or missing references)
			NWLEditor focusedNWLEditor = Common.FocusedNWLEditor;
			if (focusedNWLEditor == null || focusedNWLEditor.OnlineState.OnlineApplication != Guid.Empty)
			{
				return false;
			}
			if ((int)focusedNWLEditor.View == 0 && focusedNWLEditor.FocusedCell is AbstractNWLConnectorCell abstractNWLConnectorCell)
			{
				if (focusedNWLEditor.BranchStartPoint != null)
				{
					if (!abstractNWLConnectorCell.AcceptsBranchEnd)
					{
						return false;
					}
					if (abstractNWLConnectorCell.PossibleEndPoint && (abstractNWLConnectorCell is NWLNavigationConnectorCell || abstractNWLConnectorCell is NWLMainConnectorCell || abstractNWLConnectorCell is NWLTerminatorConnectorCell || abstractNWLConnectorCell is NWLCommonConnectorCell || abstractNWLConnectorCell is NWLDropTargetConnectorCell))
					{
						return true;
					}
					if (abstractNWLConnectorCell is NWLBoxConnectorCell)
					{
						return true;
					}
				}
				else
				{
					if (abstractNWLConnectorCell is NWLNavigationConnectorCell || abstractNWLConnectorCell is NWLMainConnectorCell || abstractNWLConnectorCell is NWLTerminatorConnectorCell || abstractNWLConnectorCell is NWLCommonConnectorCell || abstractNWLConnectorCell is NWLDropTargetConnectorCell)
					{
						return true;
					}
					if (abstractNWLConnectorCell is NWLBoxConnectorCell)
					{
						return abstractNWLConnectorCell.AcceptsBranchStart;
					}
				}
			}
			return false;
		}
	}

	public string[] BatchCommand => BATCH_COMMAND;

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.SetBranchPoint(arguments);
	}
}
