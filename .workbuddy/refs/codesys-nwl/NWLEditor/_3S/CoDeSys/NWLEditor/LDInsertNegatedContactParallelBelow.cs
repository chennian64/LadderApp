using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{6429BC1B-164B-48ae-ADC1-C41D837D5DBF}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_ld_insert_negated_contact_parallel_below.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/insert_negated_contact_parallel_below.htm")]
public class LDInsertNegatedContactParallelBelow : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertnegatedcontactparallelbelow" };

	public string Description => Strings.InsertNegatedContactParallelBelowCommand_Description;

	public override string Name => Strings.InsertNegatedContactParallelBelowCommand_Name;

	public override bool Enabled
	{
		get
		{
			//IL_0009: Unknown result type (might be due to invalid IL or missing references)
			if (base.Enabled && (int)base.Mode == 0 && _cell is NWLContactCell)
			{
				return !((NWLContactCell)_cell).Coil;
			}
			return false;
		}
	}

	public override string OptionalModifierArgument => "1";

	public override string OptionalNameArgument => string.Empty;

	public override Pos OptionalPositionArgument => Pos.Down;

	public override Icon SmallIcon => Icons.NWLContactParallelNegatedSmall;

	public string[] BatchCommand => BATCH_COMMAND;

	public override bool IsVisible(bool bContextMenu)
	{
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		if (Common.NWLEditorInFront == null)
		{
			return base.IsVisible(bContextMenu);
		}
		if ((int)base.Mode == 0 && (!bContextMenu || Common.FocusedNWLEditor != null))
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
		editor.InsertContact(arguments, bParallel: true);
	}
}
