using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{F2D9D994-7393-43c4-9283-538C8F219761}")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/_cds_cmd_fbd_ld_il_view_as_instruction_list.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/View_as_instruction_list.htm")]
public class ViewAsIL : BaseNetworkCommand, IToggleCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "viewasil" };

	public string Description => Strings.ViewAsILCommand_Description;

	public override string Name => Strings.ViewAsILCommand_Name;

	public override bool Enabled
	{
		get
		{
			NWLEditor nWLEditorInFront = Common.NWLEditorInFront;
			if (nWLEditorInFront != null)
			{
				bool bByHook = false;
				if (Common.IsILDisabled(out bByHook))
				{
					if (bByHook)
					{
						return false;
					}
					return nWLEditorInFront.ContainsILNetwork;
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
				return (int)base.Mode == 2;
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
		editor.View = (NWLDisplayMode)2;
	}
}
