using System;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.Alarm;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels.Adapter;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Adapter;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Messages;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;

internal sealed class AlarmTreeTableNode : AlarmObjectTreeTableNode, ITreeTableNode
{
	private delegate void SetFocusInPrimaryDelegate(int iRowIndex, int iColIndex);

	private IAlarm _alarm;

	private AlarmTreeTableModel _owningModel;

	private IAlarmGroupObjectEditorModelListener _alarmGroupObjectEditorModelListener;

	internal IAlarm Alarm
	{
		get
		{
			return _alarm;
		}
		set
		{
			_alarm = value;
		}
	}

	internal bool IsEmpty => _alarm == null;

	internal AlarmTreeTableNode(AlarmTreeTableModel owningModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		Initialize(null, owningModel, alarmGroupObjectEditorModelListener);
	}

	internal AlarmTreeTableNode(IAlarm alarm, AlarmTreeTableModel owningModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		Initialize(alarm, owningModel, alarmGroupObjectEditorModelListener);
	}

	private void Initialize(IAlarm alarm, AlarmTreeTableModel owningModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		_alarm = alarm;
		_owningModel = owningModel;
		_alarmGroupObjectEditorModelListener = alarmGroupObjectEditorModelListener;
	}

	internal void SetMessageID(int iWhichMessage, string stID)
	{
		IAlarm alarm = _alarm;
		IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
		if (val != null)
		{
			val.SetMessageID(iWhichMessage, stID);
		}
	}

	public int GetIndex(ITreeTableNode node)
	{
		return _owningModel.Sentinel.GetIndex(node);
	}

	public object GetValue(int nColumnIndex)
	{
		//IL_00d0: Expected O, but got Unknown
		//IL_0103: Unknown result type (might be due to invalid IL or missing references)
		//IL_0108: Unknown result type (might be due to invalid IL or missing references)
		//IL_0120: Unknown result type (might be due to invalid IL or missing references)
		object result = string.Empty;
		if (_alarm != null)
		{
			switch (nColumnIndex)
			{
			case 0:
				result = _alarm.ID;
				break;
			case 1:
				result = _alarm.ObservationType;
				break;
			case 2:
				if (_alarm.ObservationType != null)
				{
					result = DefaultDetailAdapter.CreateInstance((IConfigurable)(object)_alarm.ObservationType);
				}
				break;
			case 4:
				if (_owningModel.ExistAlarmClasses)
				{
					try
					{
						IAlarmClassObject alarmClass = _alarm.GetAlarmClass(_owningModel.ProjectHandle);
						result = ((alarmClass != null) ? ((IAlarmClassAdapter)new DefaultAlarmClassAdapter(alarmClass, _alarm, _owningModel.ProjectHandle)) : ((IAlarmClassAdapter)new NotSelectedAlarmClassAdapter()));
					}
					catch (AlarmClassNotFoundException val3)
					{
						AlarmClassNotFoundException val4 = val3;
						result = new NotFoundAlarmClassAdapter();
						string stErrMsg = string.Format(Strings.AlarmClassNotFound_Error, val4.AlarmClassName);
						int hashCode = _alarm.ID.GetHashCode();
						AlarmManagementMessageCategory.AddErrorMessage(position: ((IEditorPositionCalculator)APEnvironment.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)3, hashCode, (byte)nColumnIndex), stErrMsg: stErrMsg, iProjectHandle: _owningModel.ProjectHandle, gdObject: _owningModel.AlarmGroupObject);
					}
				}
				else
				{
					result = new NotAvailableAlarmClassAdapter();
				}
				break;
			case 5:
				result = _owningModel.TextListAdapter.GetText(_alarm.ID);
				break;
			case 3:
				result = GetStringValue(_alarm.Deactivation);
				break;
			default:
			{
				IAlarmColumnLookup2 alarmColumnLookup = Utils.GetAlarmColumnLookup(_alarm);
				int columnIndex = ((IAlarmColumnLookup)alarmColumnLookup).GetColumnIndex((AlarmProperty)7);
				int columnIndex2 = ((IAlarmColumnLookup)alarmColumnLookup).GetColumnIndex((AlarmProperty)10);
				int num = -1;
				int num2 = -1;
				if (nColumnIndex == columnIndex)
				{
					result = GetStringValue(_alarm.MinPendingTime);
				}
				else if (alarmColumnLookup.IsLatchVariable(nColumnIndex, ref num))
				{
					IAlarm alarm = _alarm;
					IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
					if (val == null)
					{
						switch (num)
						{
						case 1:
							result = GetStringValue(_alarm.LatchVariable1);
							break;
						case 2:
							result = GetStringValue(_alarm.LatchVariable2);
							break;
						}
					}
					else
					{
						result = GetStringValue(val.GetLatchVariable(num));
					}
				}
				else if (nColumnIndex == columnIndex2)
				{
					result = GetStringValue(_alarm.HigherPrioAlarm);
				}
				else if (alarmColumnLookup.IsMessageColumn(nColumnIndex, ref num2))
				{
					IAlarm alarm2 = _alarm;
					IAlarm3 val2 = (IAlarm3)(object)((alarm2 is IAlarm3) ? alarm2 : null);
					if (val2 != null)
					{
						string messageID = val2.GetMessageID(num2);
						result = _owningModel.TextListAdapter.GetText(messageID);
					}
				}
				break;
			}
			}
		}
		return result;
	}

	public bool IsEditable(int nColumnIndex)
	{
		//IL_0040: Unknown result type (might be due to invalid IL or missing references)
		//IL_0045: Invalid comparison between I4 and Unknown
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		//IL_004e: Invalid comparison between I4 and Unknown
		if (IsEmpty)
		{
			if (1 != nColumnIndex)
			{
				return 2 == nColumnIndex;
			}
			return true;
		}
		if (((IAlarmColumnLookup)Utils.GetAlarmColumnLookup(_alarm)).GetColumnIndex((AlarmProperty)7) == nColumnIndex && _alarm != null)
		{
			IObservationType observationType = _alarm.ObservationType;
			if (observationType != null)
			{
				if (5 != (int)observationType.Type)
				{
					return 6 != (int)observationType.Type;
				}
				return false;
			}
		}
		if (5 == nColumnIndex || nColumnIndex == 0)
		{
			return _owningModel.TextListAdapter.Available;
		}
		if (2 != nColumnIndex)
		{
			return true;
		}
		return !(_alarm.ObservationType is IEventObservation);
	}

	public void SetValue(int nColumnIndex, object value)
	{
		int index = GetIndex(this);
		if (IsEmpty)
		{
			if (2 == nColumnIndex)
			{
				IObservationType newInstance = ChangeAlarmDetailTreeTableNodeAction.DigitalObservation.NewInstance;
				_owningModel.RaiseAlarmAdded(this, index, 1, newInstance);
				_owningModel.RaiseAlarmChanged(this, index, nColumnIndex, value);
			}
			else
			{
				_owningModel.RaiseAlarmAdded(this, index, nColumnIndex, value);
			}
			APEnvironment.Engine.InvokeInPrimaryThread((Delegate)new SetFocusInPrimaryDelegate(SetFocusInPrimary), new object[2] { index, nColumnIndex }, true);
		}
		else
		{
			_owningModel.RaiseAlarmChanged(this, index, nColumnIndex, value);
		}
	}

	private void SetFocusInPrimary(int iRowIndex, int iColIndex)
	{
		_alarmGroupObjectEditorModelListener.FocusCell(iRowIndex, iColIndex);
	}

	private string GetStringValue(string stValue)
	{
		if (stValue == null)
		{
			return string.Empty;
		}
		return stValue;
	}
}
