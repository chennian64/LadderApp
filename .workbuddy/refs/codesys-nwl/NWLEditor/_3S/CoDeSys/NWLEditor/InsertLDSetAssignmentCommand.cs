using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{E9D08357-25BE-4b20-A312-198F879462B6}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_ld_insert_set_coil.htm")]
[AssociatedOnlineHelpTopic("codesys.chm::/insert_set_coil.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/insert_set_coil.htm")]
public class InsertLDSetAssignmentCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertsetcoil" };

	public string Description => Strings.InsertSetCoilCommand_Description;

	public override string Name => Strings.InsertSetCoilCommand_Name;

	public override string OptionalModifierArgument => "setLD";

	public override string OptionalNameArgument => string.Empty;

	public override Pos OptionalPositionArgument => Pos.End;

	public override Icon SmallIcon => Icons.NWLCoilSetSmall;

	public override bool Enabled
	{
		get
		{
			if (base.Enabled)
			{
				if (_cell is AbstractNWLConnectorCell abstractNWLConnectorCell)
				{
					return abstractNWLConnectorCell.AcceptsCoil;
				}
				if (_cell is NWLNetworkCell)
				{
					return true;
				}
				if (_cell is NWLContactCell { Coil: not false })
				{
					return true;
				}
				if (_cell is NWLExecutionControlCell)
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
		editor.InsertAssign(arguments);
	}

	public override bool IsVisible(bool bContextMenu)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		if (Common.NWLEditorInFront != null && (int)base.Mode != 0)
		{
			return false;
		}
		return base.IsVisible(bContextMenu);
	}
}
