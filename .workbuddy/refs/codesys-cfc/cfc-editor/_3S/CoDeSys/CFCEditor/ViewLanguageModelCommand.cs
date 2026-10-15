using System;
using System.Diagnostics.CodeAnalysis;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{2AB34D33-E8D6-48f6-85A0-22954B4EFDE9}")]
[SuppressMessage("AP.Patterns", "Pat002", Justification = "No F1 help available")]
public class ViewLanguageModelCommand : IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "cfc", "viewlanguagemodel" };

	public string ToolTipText => Name;

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.ViewLanguageModelCommand_Description;

	public string Name => Strings.ViewLanguageModelCommand_Name;

	public bool Enabled => Common.IsEditingCFCObject;

	public Icon SmallIcon => null;

	public Guid Category => CFCCommandCategory.TypeGuid;

	public string[] BatchCommand => BATCH_COMMAND;

	public string[] CreateBatchArguments()
	{
		return new string[0];
	}

	public bool IsVisible(bool bContextMenu)
	{
		if (bContextMenu)
		{
			return Common.FocusedCFCEditor != null;
		}
		return Common.IsEditingCFCObject;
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
		ICFCImplementationObject editedCFCObject = Common.EditedCFCObject;
		if (editedCFCObject != null)
		{
			LanguageModelDialog languageModelDialog = new LanguageModelDialog();
			languageModelDialog.Initialize(editedCFCObject);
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
