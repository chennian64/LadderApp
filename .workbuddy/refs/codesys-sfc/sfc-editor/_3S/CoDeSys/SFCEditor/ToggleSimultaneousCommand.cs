using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{D62DAF72-21C9-4c8d-AD23-6B70CCD4BEE1}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_sfc_parallel.htm")]
[AssociatedOnlineHelpTopic("core.SFCEditor.SFC.chm::/Parallel.htm")]
public class ToggleSimultaneousCommand : BaseSFCCommand, IToggleCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "sfc", "parallel" };

	public string Description => Strings.GetString("Command.ToggleSimultaneous.Description");

	public override string Name => Strings.GetString("Command.ToggleSimultaneous.Name");

	public bool RadioCheck => false;

	public bool Checked => Common.FocusedSFCEditor?.BranchModeChecked(bParallel: true) ?? false;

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

	public override Icon SmallIcon => Strings.GetIcon("ToggleSimultaneous.ico");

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
		Common.FocusedSFCEditor?.SetBranchMode(bParallel: true);
	}
}
