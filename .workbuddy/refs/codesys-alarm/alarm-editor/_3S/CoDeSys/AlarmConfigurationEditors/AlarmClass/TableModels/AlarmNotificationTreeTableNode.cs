using System;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.Notifiable;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Adapter;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;

internal sealed class AlarmNotificationTreeTableNode : AlarmObjectTreeTableNode, ITreeTableNode
{
	private delegate void SetFocusInPrimaryDelegate(int iRowIndex, int iColIndex);

	private AlarmNotificationTableColumns _alarmNotificationTableColumns;

	private IAlarmNotificationAction _alarmNotificationAction;

	private AlarmNotificationTreeTableModel _owningModel;

	private AlarmStateTransitionWrapper[] _alarmStateTransitionsWrappers;

	private IAlarmClassObjectEditorModelListener _alarmClassObjectEditorModelListener;

	internal IAlarmNotificationAction AlarmNotificationAction
	{
		get
		{
			return _alarmNotificationAction;
		}
		set
		{
			_alarmNotificationAction = value;
		}
	}

	internal AlarmStateTransitionWrapper[] AlarmStateTransitionWrappers => _alarmStateTransitionsWrappers;

	internal bool IsEmpty => _alarmNotificationAction == null;

	private int ColDeactivate => _alarmNotificationTableColumns.GetColumnIndex((AlarmNotificationActionProperty)3);

	internal int ColDetails => _alarmNotificationTableColumns.GetColumnIndex((AlarmNotificationActionProperty)2);

	internal AlarmNotificationTreeTableNode(AlarmNotificationTreeTableModel owningModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
	{
		Initialize(null, owningModel, alarmClassObjectEditorModelListener);
	}

	internal bool IsColumnIndex(int nColumnIndex, int iColumnToCheck)
	{
		bool result = false;
		switch (iColumnToCheck)
		{
		case 0:
			result = nColumnIndex == 0;
			break;
		case -1:
			result = ColDeactivate == nColumnIndex;
			break;
		}
		return result;
	}

	internal AlarmNotificationTreeTableNode(IAlarmNotificationAction alarmNotificationAction, AlarmNotificationTreeTableModel owningModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
	{
		Initialize(alarmNotificationAction, owningModel, alarmClassObjectEditorModelListener);
	}

	private void Initialize(IAlarmNotificationAction alarmNotificationAction, AlarmNotificationTreeTableModel owningModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
	{
		_alarmNotificationAction = alarmNotificationAction;
		_owningModel = owningModel;
		_alarmClassObjectEditorModelListener = alarmClassObjectEditorModelListener;
		AlarmStateTransition[] alarmStateTransitions = owningModel.AlarmStateTransitions;
		int num = alarmStateTransitions.Length;
		_alarmNotificationTableColumns = new AlarmNotificationTableColumns();
		_alarmNotificationTableColumns.Initialize(num);
		_alarmStateTransitionsWrappers = new AlarmStateTransitionWrapper[num];
		for (int i = 0; i < num; i++)
		{
			_alarmStateTransitionsWrappers[i] = new AlarmStateTransitionWrapper(alarmStateTransitions[i]);
			if (alarmNotificationAction != null)
			{
				_alarmStateTransitionsWrappers[i].Selected = alarmNotificationAction.IsRelevantTransition(alarmStateTransitions[i]);
			}
		}
	}

	public int GetIndex(ITreeTableNode node)
	{
		return _owningModel.Sentinel.GetIndex(node);
	}

	public object GetValue(int nColumnIndex)
	{
		object obj = string.Empty;
		if (_alarmNotificationAction != null)
		{
			if (nColumnIndex == 0)
			{
				obj = _alarmNotificationAction.Executable;
			}
			else if (ColDeactivate != nColumnIndex)
			{
				obj = ((ColDetails != nColumnIndex) ? ((object)_alarmStateTransitionsWrappers[nColumnIndex - 1].Selected) : DefaultDetailAdapter.CreateInstance((IConfigurable)(object)_alarmNotificationAction.Executable));
			}
			else
			{
				obj = _alarmNotificationAction.Deactivation;
				if (obj == null)
				{
					obj = string.Empty;
				}
			}
		}
		return obj;
	}

	public bool IsEditable(int nColumnIndex)
	{
		if (IsEmpty)
		{
			if (nColumnIndex != 0)
			{
				return nColumnIndex == ColDetails;
			}
			return true;
		}
		return true;
	}

	public void SetValue(int nColumnIndex, object value)
	{
		int index = GetIndex(this);
		if (IsEmpty)
		{
			if (ColDetails == nColumnIndex)
			{
				IAlarmNotifiable newInstance = ChangeAlarmNotificationDetailTreeTableNodeAction.VariableNotifiable.NewInstance;
				_owningModel.RaiseNotificationActionAdded(this, index, _alarmNotificationTableColumns.GetColumnIndex((AlarmNotificationActionProperty)1), newInstance);
				_owningModel.RaiseNotificationActionChanged(this, index, nColumnIndex, value);
			}
			else
			{
				_owningModel.RaiseNotificationActionAdded(this, index, nColumnIndex, value);
			}
			APEnvironment.Engine.InvokeInPrimaryThread((Delegate)new SetFocusInPrimaryDelegate(SetFocusInPrimary), new object[2] { index, nColumnIndex }, true);
		}
		else
		{
			_owningModel.RaiseNotificationActionChanged(this, index, nColumnIndex, value);
		}
	}

	private void SetFocusInPrimary(int iRowIndex, int iColIndex)
	{
		_alarmClassObjectEditorModelListener.FocusCell(iRowIndex, iColIndex);
	}
}
