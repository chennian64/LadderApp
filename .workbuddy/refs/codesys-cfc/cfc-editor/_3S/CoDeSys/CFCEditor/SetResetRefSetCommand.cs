using System;
using System.Drawing;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{818368CB-9BE2-4fd4-B5C2-7B38820B304E}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_set_reset_s.htm")]
[AssociatedOnlineHelpTopic("core.CFCEditor.CFC.chm::/S_Set.htm")]
public class SetResetRefSetCommand : IToggleCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[3] { "cfc", "setreset", "set" };

	public bool RadioCheck => true;

	public bool Checked => Common.FocusedCFCEditor?.IsSetResetRef((SetResetRef)1) ?? false;

	public string ToolTipText => Name;

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.SetResetRefSetCommand_Description;

	public string Name => Strings.SetResetRefSetCommand_Name;

	public bool Enabled => Common.FocusedCFCEditor?.CanSetResetRef((SetResetRef)1) ?? false;

	public Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.SetResetSetSmall.ico");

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
		Common.FocusedCFCEditor?.SetResetRef((SetResetRef)1);
	}

	public void AddedToUI()
	{
	}

	public void RemovedFromUI()
	{
	}
}
