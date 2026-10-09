#define DEBUG
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{1A674948-25A4-4420-8669-3660B1B9B51D}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_box.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Insert_Box.htm")]
public class InsertFBDBoxCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertbox" };

	public string Description => Strings.InsertBoxCommand_Description;

	public override string Name => Strings.InsertBoxCommand_Name;

	public override Pos OptionalPositionArgument
	{
		get
		{
			//IL_0012: Unknown result type (might be due to invalid IL or missing references)
			NWLEditor focusedNWLEditor = Common.FocusedNWLEditor;
			if (focusedNWLEditor != null && !focusedNWLEditor.IsOnline && (int)base.Mode == 0)
			{
				GfxCell focusedCell = focusedNWLEditor.FocusedCell;
				if (focusedCell is NWLNavigationConnectorCell)
				{
					return (focusedCell as NWLNavigationConnectorCell).Position;
				}
			}
			return Pos.Left;
		}
	}

	public override Icon SmallIcon => Icons.NWLBoxSmall;

	public override bool Enabled
	{
		get
		{
			//IL_000c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0011: Unknown result type (might be due to invalid IL or missing references)
			//IL_0012: Unknown result type (might be due to invalid IL or missing references)
			//IL_0024: Expected I4, but got Unknown
			if (base.Enabled)
			{
				NWLDisplayMode mode = base.Mode;
				switch ((int)mode)
				{
				case 0:
				case 1:
					if ((_cell is NWLNetworkCell && (((NWLNetworkCell)_cell).HiddenInsertion & Pos.End) == 0) || (_cell is NWLContactCell && !((NWLContactCell)_cell).NoDropBoxes) || (_cell is AbstractNWLConnectorCell && ((AbstractNWLConnectorCell)_cell).AcceptsBox))
					{
						return true;
					}
					break;
				case 2:
					if (_cell is NWLTextCell && ((NWLTextCell)_cell).IsILLine)
					{
						return true;
					}
					break;
				}
			}
			return false;
		}
	}

	public string[] BatchCommand => BATCH_COMMAND;

	public override string[] CreateBatchArguments()
	{
		NWLEditor focusedNWLEditor = Common.FocusedNWLEditor;
		if (focusedNWLEditor != null)
		{
			LList<string> lList = new LList<string>();
			IInputAssistantService obj = APEnvironment.CreateInputAssistantService();
			Debug.Assert(obj != null);
			LList<IInputAssistantCategory> lList2 = new LList<IInputAssistantCategory>();
			IStructuredTypesInputAssistantCategory val = APEnvironment.CreateStructuredTypesInputAssistantCategory();
			((IInputAssistantCategory)val).Name = Strings.Functionblocks;
			((IInputAssistantCategory2)val).SetFlag((CategoryFlags)2, false);
			((IInputAssistantCategory2)val).SetFlag((CategoryFlags)4096, focusedNWLEditor.Adapter.InputAssistantEnableWithNamespace);
			val.POUTypes = focusedNWLEditor.Adapter.InputAssistantTypes;
			lList2.Add((IInputAssistantCategory)(object)val);
			if (focusedNWLEditor.Adapter.InputAssistantAddPOUsCategory)
			{
				lList2.Add((IInputAssistantCategory)(object)APEnvironment.CreatePOUsInputAssistantCategory());
			}
			lList2.Add((IInputAssistantCategory)(object)focusedNWLEditor.Adapter.InputAssistantKeywordsCategory);
			if (!focusedNWLEditor.Adapter.IsSafetyBasicPOUObject)
			{
				lList2.Add((IInputAssistantCategory)(object)focusedNWLEditor.Adapter.InputAssistantConversionOperatorsCategory);
			}
			string text = obj.Invoke(lList2.ToArray(), (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, focusedNWLEditor.ProjectHandle, focusedNWLEditor.ObjectGuid, (IWin32Window)focusedNWLEditor);
			if (text != null)
			{
				lList.Add(text);
				lList.Add(string.Empty);
				lList.Add((-1L).ToString());
				lList.Add(OptionalPositionArgument.ToString());
				return focusedNWLEditor.GetSelectionAsArgument(lList);
			}
		}
		return null;
	}

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.InsertBox(arguments);
	}
}
