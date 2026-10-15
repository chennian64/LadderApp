using System;
using System.Drawing;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{AE8B8369-9A02-4114-B1DD-DC5D4F5FE820}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_set_reset_r.htm")]
[AssociatedOnlineHelpTopic("core.CFCEditor.CFC.chm::/R_Reset.htm")]
public class SetResetRefResetCommand : IToggleCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[3] { "cfc", "setreset", "reset" };

	public bool RadioCheck => true;

	public bool Checked => Common.FocusedCFCEditor?.IsSetResetRef((SetResetRef)2) ?? false;

	public string ToolTipText => Name;

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.SetResetRefResetCommand_Description;

	public string Name => Strings.SetResetRefResetCommand_Name;

	public bool Enabled => Common.FocusedCFCEditor?.CanSetResetRef((SetResetRef)2) ?? false;

	public Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.SetResetResetSmall.ico");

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
		Common.FocusedCFCEditor?.SetResetRef((SetResetRef)2);
	}

	public void AddedToUI()
	{
	}

	public void RemovedFromUI()
	{
	}
}
