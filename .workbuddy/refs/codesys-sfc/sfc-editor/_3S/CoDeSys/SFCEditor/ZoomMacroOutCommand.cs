using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{2C92DD9C-CE1A-4e30-A1C1-A7E44F512CAD}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_sfc_zoom_out_macro.htm")]
[AssociatedOnlineHelpTopic("core.SFCEditor.SFC.chm::/Zoom_out_of_macro.htm")]
public class ZoomMacroOutCommand : BaseSFCCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "sfc", "zoommacroout" };

	public string Description => Strings.GetString("Command.ZoomOutMacro.Description");

	public override string Name => Strings.GetString("Command.ZoomOutMacro.Name");

	public override bool Enabled
	{
		get
		{
			if (base.Enabled)
			{
				SFCEditor focusedSFCEditor = Common.FocusedSFCEditor;
				if (focusedSFCEditor != null)
				{
					return focusedSFCEditor.ZoomMacroEnabled(bOut: true);
				}
			}
			else if (Common.FocusedSFCViewer != null)
			{
				return true;
			}
			return false;
		}
	}

	public override Icon SmallIcon => Strings.GetIcon("ZoomOutMacro.ico");

	public string[] BatchCommand => BATCH_COMMAND;

	public override bool IsVisible(bool bContextMenu)
	{
		if (bContextMenu)
		{
			if (Common.FocusedSFCEditor == null)
			{
				return Common.FocusedSFCViewer != null;
			}
			return true;
		}
		return Common.IsEditingSFCObject;
	}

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
		SFCEditor focusedSFCEditor = Common.FocusedSFCEditor;
		if (focusedSFCEditor != null)
		{
			focusedSFCEditor.ZoomMacro(bOut: true);
		}
		else
		{
			Common.FocusedSFCViewer?.ZoomMacro(bOut: true);
		}
	}
}
