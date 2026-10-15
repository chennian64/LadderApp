using System;
using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{6D149712-6C0A-4585-A2F4-12CD3E9F2B35}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_negate.htm")]
[AssociatedOnlineHelpTopic("core.CFCEditor.CFC.chm::/Negate.htm")]
public class NegateCommand : IToggleCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "cfc", "negate" };

	public string ToolTipText => Name;

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.NegateCommand_Description;

	public string Name => Strings.NegateCommand_Name;

	public bool Enabled => Common.FocusedCFCEditor?.CanNegate ?? false;

	public Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.NegateSmall.ico");

	public Guid Category => CFCCommandCategory.TypeGuid;

	public string[] BatchCommand => BATCH_COMMAND;

	public bool Checked => Common.FocusedCFCEditor?.IsNegated ?? false;

	public bool RadioCheck => false;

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
		Common.FocusedCFCEditor?.Negate();
	}

	public void AddedToUI()
	{
	}

	public void RemovedFromUI()
	{
	}
}
