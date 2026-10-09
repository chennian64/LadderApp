using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{ACEF1039-3CAA-49e0-B712-7194FD005368}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_sfc_init_step.htm")]
[AssociatedOnlineHelpTopic("core.SFCEditor.SFC.chm::/Init_step.htm")]
public class SetInitStepCommand : BaseSFCCommand, IToggleCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "sfc", "setinitstep" };

	public string Description => Strings.GetString("Command.SetInitStep.Description");

	public override string Name => Strings.GetString("Command.SetInitStep.Name");

	public bool RadioCheck => false;

	public bool Checked => Common.FocusedSFCEditor?.InitStepChecked() ?? false;

	public override bool Enabled
	{
		get
		{
			if (base.Enabled)
			{
				SFCEditor focusedSFCEditor = Common.FocusedSFCEditor;
				if (focusedSFCEditor != null)
				{
					return focusedSFCEditor.SetInitStepEnabled();
				}
			}
			return false;
		}
	}

	public override Icon SmallIcon => Strings.GetIcon("SetInitStep.ico");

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
		Common.FocusedSFCEditor?.SetInitStep();
	}
}
