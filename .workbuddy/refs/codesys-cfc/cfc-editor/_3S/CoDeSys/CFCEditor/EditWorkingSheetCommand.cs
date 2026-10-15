using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{607B5A49-16BF-4948-812D-33B24CCD20EA}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_edit_working_sheet.htm")]
[AssociatedOnlineHelpTopic("core.CFCEditor.CFC.chm::/Edit_Working_Sheet.htm")]
public class EditWorkingSheetCommand : IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "cfc", "editworkingsheet" };

	public Guid Category => CFCCommandCategory.TypeGuid;

	public string Name => Strings.EditWorkingSheetCommand_Name;

	public string Description => Strings.EditWorkingSheetCommand_Description;

	public string ToolTipText => Name;

	public Icon SmallIcon => null;

	public Icon LargeIcon => null;

	public bool Enabled => Common.FocusedCFCEditor?.CanEditWorkingSheet ?? false;

	public string[] BatchCommand => BATCH_COMMAND;

	public string[] CreateBatchArguments()
	{
		Common.FocusedCFCEditor.GetCurrentWorkingSheetSettings(out var bAutoUpdate, out var size, out var boundingRectangle);
		EditWorkingSheetDialog editWorkingSheetDialog = new EditWorkingSheetDialog();
		editWorkingSheetDialog.Initialize(!bAutoUpdate, size.Width, size.Height, boundingRectangle);
		if (editWorkingSheetDialog.ShowDialog((IWin32Window)APEnvironment.FrameForm) != DialogResult.OK)
		{
			return null;
		}
		return new string[4]
		{
			editWorkingSheetDialog.ExplicitDimensions ? editWorkingSheetDialog.CanvasWidth.ToString() : "0",
			editWorkingSheetDialog.ExplicitDimensions ? editWorkingSheetDialog.CanvasHeight.ToString() : "0",
			editWorkingSheetDialog.XOffset.ToString(),
			editWorkingSheetDialog.YOffset.ToString()
		};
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
			return false;
		}
		if (Common.IsEditingCFCObject)
		{
			return Enabled;
		}
		return false;
	}

	public void ExecuteBatch(string[] arguments)
	{
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		//IL_0062: Unknown result type (might be due to invalid IL or missing references)
		if (arguments == null)
		{
			throw new ArgumentNullException("arguments");
		}
		if (arguments.Length < 4)
		{
			throw new BatchTooFewArgumentsException(BatchCommand, arguments.Length, 4);
		}
		if (arguments.Length > 4)
		{
			throw new BatchTooManyArgumentsException(BatchCommand, arguments.Length, 4);
		}
		int[] array = new int[4];
		for (int i = 0; i < 4; i++)
		{
			if (!int.TryParse(arguments[i], out array[i]))
			{
				throw new BatchWrongArgumentTypeException(BatchCommand, i, "int");
			}
		}
		Common.FocusedCFCEditor?.SetCurrentWorkingSheetSettings(array[0] == 0 && array[1] == 0, new Size(array[0], array[1]), new Point(array[2], array[3]));
	}
}
