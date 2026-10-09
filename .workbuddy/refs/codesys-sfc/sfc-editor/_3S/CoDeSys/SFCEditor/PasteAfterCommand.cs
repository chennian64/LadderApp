using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{88C0076A-6560-476C-9CBA-078604D44473}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_sfc_paste_after.htm")]
[AssociatedOnlineHelpTopic("core.SFCEditor.SFC.chm::/Paste_after.htm")]
public class PasteAfterCommand : BaseSFCCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "sfc", "pasteafter" };

	public override string Name => Strings.GetString("Command.PasteAfter.Name");

	public string Description => Strings.GetString("Command.PasteAfter.Description");

	public string[] BatchCommand => BATCH_COMMAND;

	public override bool Enabled => Common.FocusedSFCEditor?.CanPasteAfter ?? false;

	public override Icon SmallIcon => Strings.GetIcon("EditPasteAfter.ico");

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
		Common.FocusedSFCEditor?.Paste(bPasteAfter: true);
	}
}
