using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{1360E7E6-4106-42ad-8635-9B46FDFC20AC}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_sfc_zoom_in_macro.htm")]
[AssociatedOnlineHelpTopic("core.SFCEditor.SFC.chm::/Zoom_into_macro.htm")]
public class ZoomMacroCommand : BaseSFCCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "sfc", "zoommacroin" };

	public string Description => Strings.GetString("Command.ZoomMacro.Description");

	public override string Name => Strings.GetString("Command.ZoomMacro.Name");

	public override bool Enabled
	{
		get
		{
			if (base.Enabled)
			{
				SFCEditor focusedSFCEditor = Common.FocusedSFCEditor;
				if (focusedSFCEditor != null)
				{
					return focusedSFCEditor.ZoomMacroEnabled(bOut: false);
				}
			}
			return false;
		}
	}

	public override Icon SmallIcon => Strings.GetIcon("ZoomMacro.ico");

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
		Common.FocusedSFCEditor?.ZoomMacro(bOut: false);
	}
}
