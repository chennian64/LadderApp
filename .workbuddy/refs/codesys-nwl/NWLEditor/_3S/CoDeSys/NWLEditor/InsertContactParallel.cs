using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{57F76100-3AFA-4631-8D4C-244C02D4EED2}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_ld_insert_contact_parallel_below.htm")]
[AssociatedOnlineHelpTopic("core.nwleditor.fbdld.chm::/insert_contact_parallel_below.htm")]
public class InsertContactParallel : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertcontactparallel" };

	public string Description => Strings.InsertContactParallelCommand_Description;

	public override string Name => Strings.InsertContactParallelCommand_Name;

	public override bool Enabled
	{
		get
		{
			//IL_0009: Unknown result type (might be due to invalid IL or missing references)
			if (base.Enabled && (int)base.Mode == 0)
			{
				AbstractNWLConnectorCell abstractNWLConnectorCell = _cell as AbstractNWLConnectorCell;
				if (abstractNWLConnectorCell is NWLMainConnectorCell && (abstractNWLConnectorCell as NWLMainConnectorCell).AcceptsParallelContact)
				{
					return true;
				}
				if (_cell is NWLBoxCell && ((NWLBoxCell)_cell).AllowParallelBranch && base.Editor.GfxEdControl.SelectedCells.Count == 1)
				{
					return true;
				}
				if (_cell is NWLContactCell { Coil: false })
				{
					return true;
				}
			}
			return false;
		}
	}

	public override string OptionalModifierArgument => "0";

	public override string OptionalNameArgument => string.Empty;

	public override Pos OptionalPositionArgument => Pos.Up;

	public override Icon SmallIcon => Icons.NWLContactParallelSmall;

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
		if (_cell is NWLBoxCell)
		{
			editor.InsertParallel(arguments);
		}
		else
		{
			editor.InsertContact(arguments, bParallel: true);
		}
	}
}
