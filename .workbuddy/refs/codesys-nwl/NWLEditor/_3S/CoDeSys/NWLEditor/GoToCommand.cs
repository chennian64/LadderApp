using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{CFE30982-951A-4E58-A2CE-14A8E547CB60}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_go_to.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Goto.htm")]
public class GoToCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "goto" };

	public string Description => Strings.GoToCommand_Description;

	public override string Name => Strings.GoToCommand_Name;

	public override bool Enabled
	{
		get
		{
			if (base.Enabled && (_cell == null || _cell is NWLNetworkCell))
			{
				return true;
			}
			return false;
		}
	}

	public override Icon SmallIcon => Icons.NWLGoToSmall;

	public string[] BatchCommand => BATCH_COMMAND;

	public new void ExecuteBatch(string[] arguments)
	{
		NWLEditor nWLEditorInFront = Common.NWLEditorInFront;
		if (nWLEditorInFront != null)
		{
			nWLEditorInFront.GeneralActionsBeforeCommand();
			ExecuteBatchSpecific(nWLEditorInFront, arguments);
		}
	}

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.GoTo();
	}
}
