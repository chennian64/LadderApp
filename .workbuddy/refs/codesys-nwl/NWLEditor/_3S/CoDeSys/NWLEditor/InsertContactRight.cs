using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{8C389D15-902B-4694-825E-1EB9EC36A1A0}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_ld_insert_contact_right.htm")]
[AssociatedOnlineHelpTopic("codesys.chm::/Insert_Contact_right.htm")]
public class InsertContactRight : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertcontactright" };

	public string Description => Strings.InsertContactRightCommand_Description;

	public override string Name => Strings.InsertContactRightCommand_Name;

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
				if (_cell is NWLBoxCell)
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

	public override Pos OptionalPositionArgument => Pos.Right;

	public override Icon SmallIcon => Icons.NWLContactRightSmall;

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
