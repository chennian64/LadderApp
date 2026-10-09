using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{8049E5BC-5777-440a-991A-CEB553EE83E5}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_ld_insert_coil.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/insert_coil.htm")]
public class InsertLDAssignmentCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertcoil" };

	public string Description => Strings.InsertCoilCommand_Description;

	public override string Name => Strings.InsertCoilCommand_Name;

	public override string OptionalModifierArgument => "assignLD";

	public override string OptionalNameArgument => string.Empty;

	public override Pos OptionalPositionArgument => Pos.End;

	public override Icon SmallIcon => Icons.NWLCoilSmall;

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
