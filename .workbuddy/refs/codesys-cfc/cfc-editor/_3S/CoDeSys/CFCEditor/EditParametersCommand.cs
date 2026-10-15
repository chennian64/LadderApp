using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{EC69198B-62CC-4fc8-BF25-9D9B5FE0CF5E}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_edit_parameters.htm")]
[AssociatedOnlineHelpTopic("codesys.chm::/Edit_Parameters.htm")]
[AssociatedOnlineHelpTopic("core.CFCEditor.CFC.chm::/Edit_Parameters....htm")]
public class EditParametersCommand : IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "cfc", "editparameters" };

	public string ToolTipText => Name;

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.EditParametersCommand_Description;

	public string Name => Strings.EditParametersCommand_Name;

	public bool Enabled => Common.FocusedCFCEditor?.CanEditParameters ?? false;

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
		if (arguments == null)
		{
			throw new ArgumentNullException("arguments");
		}
		if (arguments.Length != 0)
		{
			throw new BatchTooManyArgumentsException(BatchCommand, arguments.Length, 0);
		}
		Common.FocusedCFCEditor?.EditParameters();
	}

	public void AddedToUI()
	{
	}

	public void RemovedFromUI()
	{
	}
}
