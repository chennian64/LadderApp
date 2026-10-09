using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{13E3C3BF-8A66-4bf3-AFDE-69E6A3B09C53}")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/_cds_cmd_fbd_ld_il_view_as_function_block_diagram.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/View_as_function_block_diagram.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/View_as_function_block_diagram.htm")]
public class ViewAsFBD : BaseNetworkCommand, IToggleCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "viewasfbd" };

	public string Description => Strings.ViewAsFBDCommand_Description;

	public override string Name => Strings.ViewAsFBDCommand_Name;

	public override bool Enabled
	{
		get
		{
			if (Common.NWLEditorInFront != null)
			{
				if (APEnvironment.Engine.OEMCustomization.HasValue("NWL", "ImplementationDisabledFBD") && APEnvironment.Engine.OEMCustomization.GetBoolValue("NWL", "ImplementationDisabledFBD"))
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
				return (int)base.Mode == 1;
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
		editor.View = (NWLDisplayMode)1;
	}
}
