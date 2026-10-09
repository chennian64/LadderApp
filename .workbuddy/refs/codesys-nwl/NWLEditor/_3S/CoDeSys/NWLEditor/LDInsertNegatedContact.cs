using System.Drawing;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{3AED1635-6D8A-4d26-B062-256E61AAF943}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_ld_insert_negated_contact.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/insert_negated_contact.htm")]
public class LDInsertNegatedContact : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertnegatedcontact" };

	public string Description => Strings.InsertNegatedContactCommand_Description;

	public override string Name => Strings.InsertNegatedContactCommand_Name;

	public override bool Enabled
	{
		get
		{
			//IL_0009: Unknown result type (might be due to invalid IL or missing references)
			if (base.Enabled && (int)base.Mode == 0)
			{
				if (_cell is AbstractNWLConnectorCell abstractNWLConnectorCell)
				{
					return abstractNWLConnectorCell.AcceptsContact;
				}
				if (_cell is NWLContactCell && !((NWLContactCell)_cell).Coil)
				{
					return true;
				}
				if (_cell is NWLNetworkCell)
				{
					return true;
				}
			}
			return false;
		}
	}

	public override string OptionalModifierArgument => "1";

	public override string OptionalNameArgument => string.Empty;

	public override Pos OptionalPositionArgument
	{
		get
		{
			//IL_0012: Unknown result type (might be due to invalid IL or missing references)
			NWLEditor focusedNWLEditor = Common.FocusedNWLEditor;
			if (focusedNWLEditor != null && !focusedNWLEditor.IsOnline && (int)base.Mode == 0)
			{
				GfxCell focusedCell = focusedNWLEditor.FocusedCell;
				if (focusedCell is NWLNavigationConnectorCell)
				{
					return (focusedCell as NWLNavigationConnectorCell).Position;
				}
			}
			return Pos.Left;
		}
	}

	public override Icon SmallIcon => Icons.NWLContactNegatedSmall;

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
		editor.InsertContact(arguments, bParallel: false);
	}
}
