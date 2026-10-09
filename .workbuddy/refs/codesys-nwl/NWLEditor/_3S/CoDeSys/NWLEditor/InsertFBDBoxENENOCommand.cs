#define DEBUG
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{FA85EDD6-A520-4f44-8427-0ED1D370952B}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_box_with_en_eno.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Insert_Box_ENENO.htm")]
public class InsertFBDBoxENENOCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertboxeneno" };

	public string Description => Strings.InsertBoxEnEnoCommand_Description;

	public override string Name => Strings.InsertBoxEnEnoCommand_Name;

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

	public override Icon SmallIcon => Icons.NWLBoxEnEnoSmall;

	public override bool Enabled
	{
		get
		{
			//IL_0009: Unknown result type (might be due to invalid IL or missing references)
			//IL_000e: Unknown result type (might be due to invalid IL or missing references)
			//IL_000f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0021: Expected I4, but got Unknown
			if (base.Enabled)
			{
				NWLDisplayMode mode = base.Mode;
				switch ((int)mode)
				{
				case 0:
				case 1:
					if ((_cell is NWLNetworkCell && (((NWLNetworkCell)_cell).HiddenInsertion & Pos.End) == 0) || (_cell is AbstractNWLConnectorCell && ((AbstractNWLConnectorCell)_cell).AcceptsBox))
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
			IInputAssistantService val = APEnvironment.CreateInputAssistantService();
			Debug.Assert(val != null);
			LList<IInputAssistantCategory> lList2 = new LList<IInputAssistantCategory>();
			IStructuredTypesInputAssistantCategory val2 = APEnvironment.CreateStructuredTypesInputAssistantCategory();
			((IInputAssistantCategory)val2).Name = Strings.Functionblocks;
			((IInputAssistantCategory2)val2).SetFlag((CategoryFlags)2, false);
			val2.POUTypes = (Operator[])(object)new Operator[2]
			{
				(Operator)88,
				(Operator)119
			};
			lList2.Add((IInputAssistantCategory)(object)val2);
			lList2.Add((IInputAssistantCategory)(object)APEnvironment.CreatePOUsInputAssistantCategory());
			lList2.Add((IInputAssistantCategory)(object)focusedNWLEditor.Adapter.InputAssistantKeywordsCategory);
			if (!focusedNWLEditor.Adapter.IsSafetyBasicPOUObject)
			{
				lList2.Add((IInputAssistantCategory)(object)focusedNWLEditor.Adapter.InputAssistantConversionOperatorsCategory);
			}
			string text = val.Invoke(lList2.ToArray(), (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, focusedNWLEditor.ProjectHandle, focusedNWLEditor.ObjectGuid, (IWin32Window)focusedNWLEditor);
			if (text != null)
			{
				lList.Add(text);
				lList.Add(string.Empty);
				lList.Add((-1L).ToString());
				lList.Add("eneno");
				lList.Add(string.Empty);
				return focusedNWLEditor.GetSelectionAsArgument(lList);
			}
		}
		return null;
	}

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.InsertBox(arguments);
	}

	public override bool IsVisible(bool bContextMenu)
	{
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0013: Invalid comparison between Unknown and I4
		if (bContextMenu)
		{
			return false;
		}
		if (Common.NWLEditorInFront != null && (int)base.Mode == 2)
		{
			return false;
		}
		return Common.IsEditingNWLObject;
	}
}
