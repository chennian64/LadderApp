using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{BBEFD975-2BCE-4e70-959F-8FF2D29E9D96}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_edge_detection.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Edge_Detection.htm")]
public class TriggerCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "trigger" };

	public string Description => Strings.TriggerCommand_Description;

	public override string Name => Strings.TriggerCommand_Name;

	public override string OptionalModifierArgument => "1";

	public override Icon SmallIcon
	{
		get
		{
			//IL_0008: Unknown result type (might be due to invalid IL or missing references)
			if (Common.NWLEditorInFront == null || (int)base.Mode != 0)
			{
				return Icons.NWLTriggerSmall;
			}
			return Icons.NWLLDTriggerSmall;
		}
	}

	public override bool Enabled
	{
		get
		{
			if (base.Enabled)
			{
				if (_cell is AbstractNWLConnectorCell abstractNWLConnectorCell)
				{
					if (abstractNWLConnectorCell.Ftrig || abstractNWLConnectorCell.Rtrig)
					{
						return true;
					}
					if (abstractNWLConnectorCell.Boolean.HasValue && abstractNWLConnectorCell.Boolean.Value)
					{
						if ((!(abstractNWLConnectorCell is NWLBoxConnectorCell) || !abstractNWLConnectorCell.Input) && (!(abstractNWLConnectorCell is NWLOperandConnectorCell) || abstractNWLConnectorCell.Input))
						{
							return abstractNWLConnectorCell is NWLMainConnectorCell;
						}
						return true;
					}
					return false;
				}
				if (_cell is NWLContactCell { Coil: false })
				{
					return true;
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
		editor.Trigger(arguments);
	}
}
