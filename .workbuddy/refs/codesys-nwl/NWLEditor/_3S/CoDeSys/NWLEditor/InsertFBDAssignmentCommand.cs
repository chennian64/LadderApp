using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{03D27E8B-F285-4463-A986-F5E9B262338D}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_assignment.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Insert_Assignment.htm")]
public class InsertFBDAssignmentCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertassign" };

	public string Description => Strings.InsertAssignCommand_Description;

	public override string Name => Strings.InsertAssignCommand_Name;

	public override string OptionalModifierArgument => "assign";

	public override string OptionalNameArgument => string.Empty;

	public override Pos OptionalPositionArgument => Pos.End;

	public override Icon SmallIcon => Icons.NWLAssignSmall;

	public override bool Enabled
	{
		get
		{
			//IL_001b: Unknown result type (might be due to invalid IL or missing references)
			//IL_007e: Unknown result type (might be due to invalid IL or missing references)
			//IL_0084: Invalid comparison between Unknown and I4
			//IL_00a1: Unknown result type (might be due to invalid IL or missing references)
			if (base.Enabled)
			{
				if (_cell is AbstractNWLConnectorCell abstractNWLConnectorCell)
				{
					if ((int)base.Mode == 0)
					{
						if (abstractNWLConnectorCell.Boolean.HasValue && !abstractNWLConnectorCell.Boolean.Value && abstractNWLConnectorCell.AcceptsAssignment)
						{
							return true;
						}
						return false;
					}
					if (abstractNWLConnectorCell.AcceptsAssignment)
					{
						return true;
					}
				}
				else
				{
					if (_cell is NWLContactCell { Coil: not false })
					{
						return true;
					}
					NWLTextCell nWLTextCell = _cell as NWLTextCell;
					if ((int)base.Mode == 2 && nWLTextCell != null && nWLTextCell.IsILLine)
					{
						return true;
					}
					if (_cell is NWLNetworkCell && (int)base.Mode != 0 && (((NWLNetworkCell)_cell).HiddenInsertion & Pos.End) == 0)
					{
						return true;
					}
					if (_cell is NWLExecutionControlCell)
					{
						return true;
					}
				}
			}
			return false;
		}
	}

	public string[] BatchCommand => BATCH_COMMAND;

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.InsertAssign(arguments);
	}

	public override bool IsVisible(bool bContextMenu)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_000e: Invalid comparison between Unknown and I4
		if (Common.NWLEditorInFront != null && (int)base.Mode == 2)
		{
			return false;
		}
		return base.IsVisible(bContextMenu);
	}
}
