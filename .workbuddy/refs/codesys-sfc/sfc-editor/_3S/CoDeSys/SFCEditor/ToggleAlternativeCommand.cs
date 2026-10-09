using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{DB8A975D-3AA8-432c-92F8-069D3395A48B}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_sfc_alternative.htm")]
[AssociatedOnlineHelpTopic("core.SFCEditor.SFC.chm::/Alternative.htm")]
public class ToggleAlternativeCommand : BaseSFCCommand, IToggleCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "sfc", "alternative" };

	public string Description => Strings.GetString("Command.ToggleAlternative.Description");

	public override string Name => Strings.GetString("Command.ToggleAlternative.Name");

	public bool RadioCheck => false;

	public bool Checked => Common.FocusedSFCEditor?.BranchModeChecked(bParallel: false) ?? false;

	public override bool Enabled
	{
		get
		{
			if (base.Enabled)
			{
				SFCEditor focusedSFCEditor = Common.FocusedSFCEditor;
				if (focusedSFCEditor != null)
				{
					return focusedSFCEditor.BranchModeEnabled();
				}
			}
			return false;
		}
	}

	public override Icon SmallIcon => Strings.GetIcon("ToggleAlternative.ico");

	public string[] BatchCommand => BATCH_COMMAND;

	public void ExecuteBatch(string[] arguments)
	{
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		if (APEnvironment.Engine.Frame == null)
		{
			throw new BatchInteractiveException(BatchCommand);
		}
		if (arguments == null)
		{
			throw new ArgumentNullException("arguments");
		}
		if (arguments.Length != 0)
		{
			throw new BatchTooManyArgumentsException(BatchCommand, arguments.Length, 0);
		}
		Common.FocusedSFCEditor?.SetBranchMode(bParallel: false);
	}
}
