using System.Drawing;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{0F4655B0-906C-4c58-8C20-47417AF9A4A4}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_ld_insert_contact.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Insert_Contact.htm")]
public class InsertContact : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertcontact" };

	public string Description => Strings.InsertContactCommand_Description;

	public override string Name => Strings.InsertContactCommand_Name;

	public override bool Enabled
	{
		get
		{
			//IL_000c: Unknown result type (might be due to invalid IL or missing references)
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
				if (_cell is IHasRelatedCell && (_cell as IHasRelatedCell).MainRelatedCell is NWLContactCell && !((_cell as IHasRelatedCell).MainRelatedCell as NWLContactCell).Coil)
				{
					return true;
				}
			}
			return false;
		}
	}

	public override string OptionalModifierArgument => "0";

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

	public override Icon SmallIcon => Icons.NWLContactSmall;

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
