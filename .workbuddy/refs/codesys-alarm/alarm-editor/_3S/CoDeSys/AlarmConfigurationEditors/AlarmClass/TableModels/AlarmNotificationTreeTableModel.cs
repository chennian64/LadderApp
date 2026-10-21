using System;
using System.Collections.Generic;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Renderer;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Renderer;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;

public sealed class AlarmNotificationTreeTableModel : AbstractTreeTableModel
{
	internal delegate void AlarmNotificationEventHandler(AlarmNotificationTreeTableNode node, int iRow, int iCol, object value);

	private class AlarmNotifiableIconComboBoxTreeTableViewEditor : IconComboBoxTreeTableViewEditor
	{
		private string[] _stComboItems;

		internal AlarmNotifiableIconComboBoxTreeTableViewEditor(List<IconComboBoxItem> comboBoxItems)
			: base(comboBoxItems)
		{
			_stComboItems = new string[comboBoxItems.Count];
			for (int i = 0; i < comboBoxItems.Count; i++)
			{
				_stComboItems[i] = comboBoxItems[i].Text;
			}
		}

		public override int GetIndexToSelect(object value)
		{
			//IL_0012: Unknown result type (might be due to invalid IL or missing references)
			int result = -1;
			if (value != null && value is IAlarmNotifiable)
			{
				int num = 0;
				bool flag = false;
				string name = ((IConfigurable)(IAlarmNotifiable)value).Name;
				while (num < _stComboItems.Length && !flag)
				{
					if (name.Equals(_stComboItems[num]))
					{
						flag = true;
						result = num;
					}
					else
					{
						num++;
					}
				}
			}
			return result;
		}
	}

	private static Dictionary<Type, string> s_MapIAlarmNotifiableToIconName;

	private int _iRowCount;

	private AcknowledgeMethod _acknowledgeMethod;

	private AlarmStateTransition[] _transitions;

	private IAlarmClassObjectEditorModelListener _alarmClassObjectEditorModelListener;

	internal AcknowledgeMethod AcknowledgeMethod => _acknowledgeMethod;

	internal AlarmStateTransition[] AlarmStateTransitions => _transitions;

	internal int RowCount => base.UnderlyingModel.Sentinel.ChildCount;

	internal AlarmNotificationTreeTableNode[] Nodes
	{
		get
		{
			int childCount = base.UnderlyingModel.Sentinel.ChildCount;
			AlarmNotificationTreeTableNode[] array = new AlarmNotificationTreeTableNode[childCount];
			for (int i = 0; i < childCount; i++)
			{
				array[i] = (AlarmNotificationTreeTableNode)base.UnderlyingModel.Sentinel.GetChild(i);
			}
			return array;
		}
	}

	internal event AlarmNotificationEventHandler AlarmNotificationAdded;

	internal event AlarmNotificationEventHandler AlarmNotificationChanged;

	static AlarmNotificationTreeTableModel()
	{
		s_MapIAlarmNotifiableToIconName = new Dictionary<Type, string>();
		s_MapIAlarmNotifiableToIconName.Add(typeof(IVariableNotifiable), "NotifiableVariableSmall.ico");
		s_MapIAlarmNotifiableToIconName.Add(typeof(IMessageNotifiable), "NotifiableMessageSmall.ico");
		s_MapIAlarmNotifiableToIconName.Add(typeof(IExecuteNotifiable), "NotifiableExecuteSmall.ico");
		s_MapIAlarmNotifiableToIconName.Add(typeof(ICallNotifiable), "NotifiableCallSmall.ico");
	}

	internal AlarmNotificationTreeTableModel(IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener, IAlarmNotifiable[] possibleNotifiables, AcknowledgeMethod acknowledgeMethod, IAlarmNotificationAction[] notificationActions, int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategoriesDeactivation, IInputAssistantCategory[] intelliSenseCategoriesDeactivation, IInputAssistantCategory[] inputAssistantCategoriesDetail, IInputAssistantCategory[] intelliSenseCategoriesDetail, IInputAssistantCategoriesProvider inputAssistantCategoriesProvider)
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0072: Unknown result type (might be due to invalid IL or missing references)
		_alarmClassObjectEditorModelListener = alarmClassObjectEditorModelListener;
		_acknowledgeMethod = acknowledgeMethod;
		List<IconComboBoxItem> list = new List<IconComboBoxItem>();
		for (int i = 0; i < possibleNotifiables.Length; i++)
		{
			list.Add(new IconComboBoxItem(((IConfigurable)possibleNotifiables[i]).Name, DetermineIcon(possibleNotifiables[i]), possibleNotifiables[i]));
		}
		base.UnderlyingModel.AddColumn(Strings.NotificationTableAction_Label, HorizontalAlignment.Left, new AlarmNotifiableTreeTableViewRenderer(100), new AlarmNotifiableIconComboBoxTreeTableViewEditor(list), bEditable: true);
		IAlarmStateGraph val = APEnvironment.AlarmStateGraphFactory.CreateInstance(acknowledgeMethod);
		_transitions = val.Transitions;
		for (int j = 0; j < _transitions.Length; j++)
		{
			base.UnderlyingModel.AddColumn(Utils.GetAlarmStateTransitionName(_transitions[j]), HorizontalAlignment.Left, CheckBoxTreeTableViewRenderer.CheckBox, CheckBoxTreeTableViewEditor.CheckBox, bEditable: true);
		}
		SingleLineIECTextEditorControlTreeTableViewEditor editor = new SingleLineIECTextEditorControlTreeTableViewEditor(iProjectHandle, applObjectGuid, inputAssistantCategoriesDetail, intelliSenseCategoriesDetail, 180, IsNotEmpty, inputAssistantCategoriesProvider, 0, alarmClassObjectEditorModelListener, this);
		base.UnderlyingModel.AddColumn(Strings.NotificationTableDetails_Label, HorizontalAlignment.Left, new DetailTreeTableViewRenderer(180, bDisabled: false, Strings.AddNewNotificationActionHint_Text), editor, bEditable: true);
		SingleLineIECTextEditorControlTreeTableViewEditor singleLineIECTextEditorControlTreeTableViewEditor = new SingleLineIECTextEditorControlTreeTableViewEditor(iProjectHandle, applObjectGuid, inputAssistantCategoriesDeactivation, intelliSenseCategoriesDeactivation, 175, IsNotEmpty, alarmClassObjectEditorModelListener, this);
		base.UnderlyingModel.AddColumn(Strings.NotificationTableDeactivate_Label, HorizontalAlignment.Left, singleLineIECTextEditorControlTreeTableViewEditor, singleLineIECTextEditorControlTreeTableViewEditor, bEditable: true);
		_iRowCount = 0;
		if (notificationActions != null && notificationActions.Length != 0)
		{
			for (int k = 0; k < notificationActions.Length; k++)
			{
				AlarmNotificationTreeTableNode node = new AlarmNotificationTreeTableNode(notificationActions[k], this, _alarmClassObjectEditorModelListener);
				base.UnderlyingModel.AddRootNode(node);
				_iRowCount++;
			}
		}
		EnsureEmptyNode();
	}

	internal static Icon DetermineIcon(IAlarmNotifiable alarmNotifiable)
	{
		Icon result = null;
		string text = null;
		foreach (Type item in (IEnumerable<Type>)s_MapIAlarmNotifiableToIconName.Keys)
		{
			if (null != item && item.IsAssignableFrom(((object)alarmNotifiable).GetType()))
			{
				text = s_MapIAlarmNotifiableToIconName[item];
				break;
			}
		}
		if (text != null)
		{
			result = APEnvironment.Engine.ResourceManager.GetIcon(typeof(AlarmNotificationTreeTableModel), "_3S.CoDeSys.AlarmConfigurationEditors.Resources." + text);
		}
		return result;
	}

	internal void EnsureEmptyNode()
	{
		bool flag = true;
		ITreeTableNode sentinel = base.Sentinel;
		int childCount = sentinel.ChildCount;
		if (0 < childCount)
		{
			flag = !(sentinel.GetChild(childCount - 1) as AlarmNotificationTreeTableNode).IsEmpty;
		}
		if (flag)
		{
			AlarmNotificationTreeTableNode node = new AlarmNotificationTreeTableNode(this, _alarmClassObjectEditorModelListener);
			base.UnderlyingModel.AddRootNode(node);
			_iRowCount++;
		}
	}

	internal void DeleteRow(int iIndex)
	{
		base.UnderlyingModel.RemoveRootNode(iIndex);
		_iRowCount--;
	}

	internal void InsertRow(AlarmNotificationTreeTableNode node, int iIndex)
	{
		if (0 <= iIndex && iIndex < _iRowCount)
		{
			base.UnderlyingModel.InsertRootNode(iIndex, node);
			_iRowCount++;
		}
		else if (iIndex == _iRowCount)
		{
			base.UnderlyingModel.AddRootNode(node);
			_iRowCount++;
		}
	}

	internal void Merge(AlarmNotificationTreeTableModel other)
	{
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		AlarmNotificationTreeTableNode[] nodes = other.Nodes;
		if (nodes == null)
		{
			return;
		}
		for (int i = 0; i < nodes.Length; i++)
		{
			if (nodes[i].AlarmNotificationAction != null)
			{
				AlarmNotificationTreeTableNode node = new AlarmNotificationTreeTableNode(APEnvironment.AlarmNotificationActionFactory.CreateInstance(_acknowledgeMethod, nodes[i].AlarmNotificationAction), this, _alarmClassObjectEditorModelListener);
				InsertRow(node, i);
			}
		}
	}

	internal void RaiseChanged(AlarmNotificationTreeTableNode node)
	{
		base.RaiseChanged(new TreeTableModelEventArgs(base.Sentinel, base.Sentinel.GetIndex(node), node));
	}

	internal void RaiseNotificationActionAdded(AlarmNotificationTreeTableNode node, int iRow, int iCol, object value)
	{
		if (this.AlarmNotificationAdded != null)
		{
			this.AlarmNotificationAdded(node, iRow, iCol, value);
		}
		EnsureEmptyNode();
	}

	internal void RaiseNotificationActionChanged(AlarmNotificationTreeTableNode node, int iRow, int iCol, object value)
	{
		if (this.AlarmNotificationChanged != null)
		{
			this.AlarmNotificationChanged(node, iRow, iCol, value);
		}
	}

	private bool IsNotEmpty(TreeTableViewNode node)
	{
		bool result = true;
		if (0 < node.CellValues.Count)
		{
			result = node.CellValues[0] is IAlarmNotifiable;
		}
		return result;
	}
}
