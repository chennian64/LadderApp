using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{59BE6273-9882-4656-B832-92A1F57BBFE1}")]
public class IncurParameterValuesCommand : IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "cfc", "incurparametervalues" };

	public Guid Category => CFCCommandCategory.TypeGuid;

	public string Name => Strings.IncurPreparedParametersCommand_Name;

	public string Description => Strings.IncurPreparedParametersCommand_Description;

	public string ToolTipText => Name;

	public Icon SmallIcon => null;

	public Icon LargeIcon => SmallIcon;

	public bool Enabled => Common.FocusedCFCEditor?.CanIncurPreparedParameters ?? false;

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
		Common.FocusedCFCEditor?.IncurPreparedParameters();
	}
}
