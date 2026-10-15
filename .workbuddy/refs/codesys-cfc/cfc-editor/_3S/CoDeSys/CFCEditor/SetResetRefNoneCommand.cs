using System;
using System.Drawing;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{B67D035F-4F87-4e69-BCB8-ED7807DF818D}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_set_reset_none.htm")]
[AssociatedOnlineHelpTopic("core.CFCEditor.CFC.chm::/None.htm")]
public class SetResetRefNoneCommand : IToggleCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[3] { "cfc", "setreset", "none" };

	public bool RadioCheck => true;

	public bool Checked => Common.FocusedCFCEditor?.IsSetResetRef((SetResetRef)0) ?? false;

	public string ToolTipText => Name;

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.SetResetRefNoneCommand_Description;

	public string Name => Strings.SetResetRefNoneCommand_Name;

	public bool Enabled => Common.FocusedCFCEditor?.CanSetResetRef((SetResetRef)0) ?? false;

	public Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.SetResetNoneSmall.ico");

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
		Common.FocusedCFCEditor?.SetResetRef((SetResetRef)0);
	}

	public void AddedToUI()
	{
	}

	public void RemovedFromUI()
	{
	}
}
