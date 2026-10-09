using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{8EE67F5C-1758-405c-B94C-60B2577D2364}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_remove_unused_fb_call_parameters.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/removeunusedfbcallparameters.htm")]
public class RemoveUnusedFBParams : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "removeunusedfbparams" };

	public string Description => Strings.RemoveUnusedFBParamsCommand_Description;

	public override string Name => Strings.RemoveUnusedFBParamsCommand_Name;

	public override Icon SmallIcon => Icons.NWLRemoveUnusedParamSmall;

	public override bool Enabled
	{
		get
		{
			if (base.Enabled)
			{
				return _cell is NWLBoxCell;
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
		if ((int)base.Mode != 2)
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
		editor.RemoveUnusedFBParams(arguments);
	}
}
