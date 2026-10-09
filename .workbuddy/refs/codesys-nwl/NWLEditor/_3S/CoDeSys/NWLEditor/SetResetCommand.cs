using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{EB93457F-CA4E-4454-9227-26FBA297A10D}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_set_reset.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Set_Reset.htm")]
public class SetResetCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "set" };

	public string Description => Strings.SetCommand_Description;

	public override string Name => Strings.SetCommand_Name;

	public override string OptionalModifierArgument => "1";

	public override Icon SmallIcon => Icons.NWLSetResetSetSmall;

	public override bool Enabled
	{
		get
		{
			if (base.Enabled)
			{
				if (_cell is NWLContactCell { Coil: not false })
				{
					return true;
				}
				if (_cell is AbstractNWLConnectorCell)
				{
					AbstractNWLConnectorCell abstractNWLConnectorCell = _cell as AbstractNWLConnectorCell;
					if (abstractNWLConnectorCell is NWLOperandConnectorCell && abstractNWLConnectorCell.Input)
					{
						return true;
					}
					if (abstractNWLConnectorCell is NWLBoxConnectorCell && !abstractNWLConnectorCell.Input && abstractNWLConnectorCell.AcceptsOperand && abstractNWLConnectorCell.Boolean.HasValue && abstractNWLConnectorCell.Boolean.Value)
					{
						return true;
					}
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
		editor.SetReset(arguments);
	}
}
