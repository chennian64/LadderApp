using System;
using System.Drawing;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{4C60A44C-2AA9-477D-B20E-AF08A6FD1EB5}")]
public class SetResetRefRefCommand : IToggleCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[3] { "cfc", "setreset", "ref" };

	public bool RadioCheck => true;

	public bool Checked => Common.FocusedCFCEditor?.IsSetResetRef((SetResetRef)3) ?? false;

	public Guid Category => CFCCommandCategory.TypeGuid;

	public string Name => Strings.SetResetRefRefCommand_Name;

	public string Description => Strings.SetResetRefRefCommand_Description;

	public string ToolTipText => Name;

	public Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.RefAssignSmall.ico");

	public Icon LargeIcon => SmallIcon;

	public bool Enabled => Common.FocusedCFCEditor?.CanSetResetRef((SetResetRef)3) ?? false;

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
		Common.FocusedCFCEditor?.SetResetRef((SetResetRef)3);
	}
}
