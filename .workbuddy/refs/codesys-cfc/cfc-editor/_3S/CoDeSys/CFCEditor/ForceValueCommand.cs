using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Breakpoints;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{730A3273-D2F8-48A7-8FAB-B2FF64D83E52}")]
[AssociatedOnlineHelpTopic("CODESYS.chm::/_cds_cmd_cfc_force_functionblock_input.htm")]
public class ForceValueCommand : IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "cfc", "forcevalue" };

	public string[] BatchCommand => BATCH_COMMAND;

	public Guid Category => CFCCommandCategory.TypeGuid;

	public string Description => Strings.ForceValueCommand_Description;

	public bool Enabled => Common.FocusedCFCEditor?.CanForceValue ?? false;

	public Icon LargeIcon => SmallIcon;

	public string Name => Strings.ForceValueCommand_Name;

	public Icon SmallIcon => null;

	public string ToolTipText => Description;

	public void AddedToUI()
	{
	}

	public string[] CreateBatchArguments()
	{
		CFCEditor focusedCFCEditor = Common.FocusedCFCEditor;
		focusedCFCEditor.GetSelection(out var nPosition, out var _);
		ICFCItem obj = focusedCFCEditor.ImplementationObject.Find(nPosition);
		ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
		if (val != null)
		{
			IPreCompileContext precompileContext = Common.GetPrecompileContext(focusedCFCEditor.ProjectHandle, focusedCFCEditor.ObjectGuid);
			ItemInfo itemInfo = ((precompileContext != null) ? Common.GetItemInfoForPin(precompileContext, val, focusedCFCEditor.ObjectGuid, focusedCFCEditor.ProjectHandle) : null);
			if (itemInfo != null)
			{
				ForceValueDialog forceValueDialog = new ForceValueDialog();
				object owner = ((ICFCItem)val).OwningList.Owner;
				ICFCItem val2 = (ICFCItem)((owner is ICFCItem) ? owner : null);
				Guid applicationGuid = Common.GetApplicationGuid(focusedCFCEditor.ProjectHandle, focusedCFCEditor.ObjectGuid);
				IBPManager7 bPMgrOrNull = APEnvironment.BPMgrOrNull;
				IBP[] array = ((bPMgrOrNull != null) ? bPMgrOrNull.GetBreakpoints(applicationGuid, focusedCFCEditor.ProjectHandle, focusedCFCEditor.ObjectGuid) : null) ?? null;
				IBP4 val3 = null;
				if (array != null)
				{
					IBP[] array2 = array;
					foreach (IBP val4 in array2)
					{
						PositionHelper.SplitPosition(val4.Position, out var nPositionId, out var _);
						if (nPositionId == val2.Id)
						{
							val3 = (IBP4)(object)((val4 is IBP4) ? val4 : null);
							break;
						}
					}
				}
				string forcedValue = null;
				try
				{
					if (val3 != null && val3.CodeToExecute.Contains(itemInfo.LocalInstancePath))
					{
						string[] array3 = val3.CodeToExecute.Substring(val3.CodeToExecute.IndexOf(itemInfo.LocalInstancePath)).Split(new string[1] { ":=" }, StringSplitOptions.RemoveEmptyEntries);
						if (array3.Length >= 2)
						{
							forcedValue = array3[1].Trim().Replace(";", "");
						}
					}
				}
				catch
				{
				}
				forceValueDialog.Initialize(itemInfo.LocalInstancePath, itemInfo.Type, forcedValue, applicationGuid);
				if (forceValueDialog.ShowDialog((IWin32Window)APEnvironment.FrameForm) == DialogResult.OK)
				{
					if (forceValueDialog.ForcedValue != null)
					{
						string text = $"{itemInfo.LocalInstancePath} := {forceValueDialog.ForcedValue};";
						return new string[4]
						{
							val2.Id.ToString(),
							((ICFCItem)val).Id.ToString(),
							text,
							forceValueDialog.RemovePreparation.ToString()
						};
					}
					if (forceValueDialog.RemovePreparation)
					{
						return new string[4]
						{
							val2.Id.ToString(),
							((ICFCItem)val).Id.ToString(),
							itemInfo.LocalInstancePath,
							forceValueDialog.RemovePreparation.ToString()
						};
					}
				}
			}
		}
		return null;
	}

	public void ExecuteBatch(string[] arguments)
	{
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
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
		Common.FocusedCFCEditor?.ForceValue(arguments);
	}

	public bool IsVisible(bool bContextMenu)
	{
		if (bContextMenu)
		{
			if (Enabled)
			{
				return Common.FocusedCFCEditor != null;
			}
			return false;
		}
		return Common.IsEditingCFCObject;
	}

	public void RemovedFromUI()
	{
	}
}
