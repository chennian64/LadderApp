using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{E3245D0E-49BC-4272-9D6A-A49C7C65FBD9}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_view_ladder_logic.htm")]
[AssociatedOnlineHelpTopic("codesys.chm::/View_as_ladder_logic.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/View_as_ladder_logic.htm")]
public class ViewAsLD : BaseNetworkCommand, IToggleCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "viewasladder" };

	public string Description => Strings.ViewAsLadderCommand_Description;

	public override string Name => Strings.ViewAsLadderCommand_Name;

	public override bool Enabled
	{
		get
		{
			if (Common.NWLEditorInFront != null)
			{
				if (APEnvironment.Engine.OEMCustomization.HasValue("NWL", "ImplementationDisabledLD") && APEnvironment.Engine.OEMCustomization.GetBoolValue("NWL", "ImplementationDisabledLD"))
				{
					return false;
				}
				return true;
			}
			return false;
		}
	}

	public override Icon SmallIcon => null;

	public string[] BatchCommand => BATCH_COMMAND;

	public bool Checked
	{
		get
		{
			//IL_0008: Unknown result type (might be due to invalid IL or missing references)
			//IL_000e: Invalid comparison between Unknown and I4
			if (Common.FocusedNWLEditor != null)
			{
				return (int)base.Mode == 0;
			}
			return false;
		}
	}

	public bool RadioCheck => true;

	public override bool IsVisible(bool bContextMenu)
	{
		if (!bContextMenu && base.IsVisible(bContextMenu))
		{
			return Enabled;
		}
		return false;
	}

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
		editor.View = (NWLDisplayMode)0;
	}
}
