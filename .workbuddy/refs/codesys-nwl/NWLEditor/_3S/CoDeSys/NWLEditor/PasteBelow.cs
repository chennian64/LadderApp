using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{1B56DD12-8853-4946-BFB2-ACD130C29E79}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_ld_paste_contacts_paste_below.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Paste_below.htm")]
public class PasteBelow : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "pastebelow" };

	public string Description => Strings.PasteBelowCommand_Description;

	public override string Name => Strings.PasteBelowCommand_Name;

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

	public override Icon SmallIcon => null;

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
		editor.LadderPaste(arguments, Pos.Down);
	}
}
