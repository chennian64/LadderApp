using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{147C903A-E420-40b4-9146-8A8B043E907E}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_toggle_network_comment_state.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Toggle_network_comment_state.htm")]
public class ToggleNetworkOutCommentState : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "togglenetworkoutcomment" };

	public string Description => Strings.ToggleNetworkOutCommentStateCommand_Description;

	public override string Name => Strings.ToggleNetworkOutCommentStateCommand_Name;

	public override Icon SmallIcon => Icons.NWLCommentOutSmall;

	public override bool Enabled
	{
		get
		{
			//IL_0016: Unknown result type (might be due to invalid IL or missing references)
			//IL_001c: Invalid comparison between Unknown and I4
			if (base.Enabled)
			{
				if (!(_cell is NWLNetworkCell))
				{
					return (int)base.Mode == 2;
				}
				return true;
			}
			return false;
		}
	}

	public string[] BatchCommand => BATCH_COMMAND;

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.ToggleNetworkOutCommentState(arguments);
	}
}
