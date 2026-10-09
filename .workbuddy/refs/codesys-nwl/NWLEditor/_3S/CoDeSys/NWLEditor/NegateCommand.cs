using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{F749F995-845E-440c-985B-D5D96480AEC2}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_negation.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Negation.htm")]
public class NegateCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "negate" };

	public string Description => Strings.NegateCommand_Description;

	public override string Name => Strings.NegateCommand_Name;

	public override Icon SmallIcon
	{
		get
		{
			//IL_0008: Unknown result type (might be due to invalid IL or missing references)
			if (Common.NWLEditorInFront == null || (int)base.Mode != 0)
			{
				return Icons.NWLNegateSmall;
			}
			return Icons.NWLLDNegateSmall;
		}
	}

	public override bool Enabled
	{
		get
		{
			if (base.Enabled)
			{
				if (_cell is NWLContactCell)
				{
					return true;
				}
				if (_cell is AbstractNWLConnectorCell)
				{
					AbstractNWLConnectorCell abstractNWLConnectorCell = _cell as AbstractNWLConnectorCell;
					if (abstractNWLConnectorCell.Negation)
					{
						return true;
					}
					if (abstractNWLConnectorCell is NWLBranchConnectorCell && !abstractNWLConnectorCell.Input)
					{
						return false;
					}
					if (abstractNWLConnectorCell is NWLBraceConnectorCell)
					{
						return false;
					}
					if (!abstractNWLConnectorCell.Boolean.HasValue)
					{
						return true;
					}
					return abstractNWLConnectorCell.Boolean.Value;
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
		editor.Negate(arguments);
	}
}
