using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{7391DD33-08D9-4644-94BD-BD9895BCF41D}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_fbd_ld_il_element_network.htm")]
[AssociatedOnlineHelpTopic("codesys.chm::/f_fbd_ld_il_editor.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.Editor.chm::/Network.htm")]
public class ViewLanguageModelCommand : IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "nwl", "viewlanguagemodel" };

	public string ToolTipText => Name;

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.ViewLanguageModelCommand_Description;

	public string Name => Strings.ViewLanguageModelCommand_Name;

	public bool Enabled => Common.IsEditingNWLObject;

	public Icon SmallIcon => null;

	public Guid Category => NWLCommandCategory.TypeGuid;

	public string[] BatchCommand => BATCH_COMMAND;

	public string[] CreateBatchArguments()
	{
		return new string[0];
	}

	public bool IsVisible(bool bContextMenu)
	{
		if (bContextMenu)
		{
			return Common.FocusedNWLEditor != null;
		}
		return Common.IsEditingNWLObject;
	}

	public void ExecuteBatch(string[] arguments)
	{
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		if (arguments == null)
		{
			throw new ArgumentNullException("arguments");
		}
		if (arguments.Length != 0)
		{
			throw new BatchTooManyArgumentsException(BatchCommand, arguments.Length, 0);
		}
		if (((IEngine)APEnvironment.Engine).Frame == null)
		{
			throw new BatchInteractiveException(BatchCommand);
		}
		INWLImplementationObject editedNWLObject = Common.EditedNWLObject;
		if (editedNWLObject != null)
		{
			LanguageModelDialog languageModelDialog = new LanguageModelDialog();
			languageModelDialog.Initialize(editedNWLObject);
			languageModelDialog.ShowDialog((IWin32Window)APEnvironment.FrameForm);
		}
	}

	public void AddedToUI()
	{
	}

	public void RemovedFromUI()
	{
	}
}
