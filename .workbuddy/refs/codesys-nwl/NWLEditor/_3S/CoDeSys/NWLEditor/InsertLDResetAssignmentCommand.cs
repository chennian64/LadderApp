using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{A8C3E6B3-3A14-4a9b-A3EA-F47AE446C824}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_ld_insert_reset_coil.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/insert_reset_coil.htm")]
public class InsertLDResetAssignmentCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertresetcoil" };

	public string Description => Strings.InsertResetCoilCommand_Description;

	public override string Name => Strings.InsertResetCoilCommand_Name;

	public override string OptionalModifierArgument => "resetLD";

	public override string OptionalNameArgument => string.Empty;

	public override Pos OptionalPositionArgument => Pos.End;

	public override Icon SmallIcon => Icons.NWLCoilResetSmall;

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
