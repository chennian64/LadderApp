using System;
using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{C812F0EE-5F4E-4de8-BBEA-0C620EFF4A96}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_remove_unused_pins.htm")]
[AssociatedOnlineHelpTopic("core.CFCEditor.CFC.chm::/Remove_unused_pins.htm")]
public class RemoveUnusedPinsCommand : IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "cfc", "removeunusedpins" };

	public Guid Category => CFCCommandCategory.TypeGuid;

	public string Name => Strings.RemoveUnusedPinsCommand_Name;

	public string Description => Strings.RemoveUnusedPinsCommand_Description;

	public string ToolTipText => Name;

	public Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.RemoveUnusedPinsSmall.ico");

	public Icon LargeIcon => SmallIcon;

	public bool Enabled => Common.FocusedCFCEditor?.CanRemoveUnusedPins ?? false;

	public string[] BatchCommand => BATCH_COMMAND;

	public string[] CreateBatchArguments()
	{
		return new string[0];
	}

	public void AddedToUI()
	{
	}

	public void RemovedFromUI()
	{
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
		Common.FocusedCFCEditor?.RemoveUnusedPins();
	}
}
