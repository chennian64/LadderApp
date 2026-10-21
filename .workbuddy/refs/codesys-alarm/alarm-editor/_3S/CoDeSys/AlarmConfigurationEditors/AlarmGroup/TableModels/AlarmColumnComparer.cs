using System.Collections;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Adapter;
using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;

internal sealed class AlarmColumnComparer : IComparer
{
	internal const int LESS = -1;

	internal const int EQUAL = 0;

	internal const int GREATER = 1;

	private int _iColumn = -1;

	private bool _bAscending = true;

	internal AlarmColumnComparer(int iColumnIndex, bool bAscending)
	{
		_iColumn = iColumnIndex;
		_bAscending = bAscending;
	}

	public int Compare(object x, object y)
	{
		//IL_0071: Unknown result type (might be due to invalid IL or missing references)
		//IL_0076: Unknown result type (might be due to invalid IL or missing references)
		//IL_007b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0089: Unknown result type (might be due to invalid IL or missing references)
		//IL_008e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0093: Unknown result type (might be due to invalid IL or missing references)
		AlarmTreeTableNode alarmTreeTableNode = (AlarmTreeTableNode)x;
		AlarmTreeTableNode alarmTreeTableNode2 = (AlarmTreeTableNode)y;
		int num = 0;
		if (alarmTreeTableNode.IsEmpty && alarmTreeTableNode2.IsEmpty)
		{
			return 0;
		}
		if (alarmTreeTableNode.IsEmpty)
		{
			return 1;
		}
		if (alarmTreeTableNode2.IsEmpty)
		{
			return -1;
		}
		string text = null;
		string text2 = null;
		switch (_iColumn)
		{
		case 1:
		{
			ObservationType type = ((IObservationType)alarmTreeTableNode.GetValue(_iColumn)).Type;
			ObservationType type2 = ((IObservationType)alarmTreeTableNode2.GetValue(_iColumn)).Type;
			num = ((object)(ObservationType)(ref type)).ToString().CompareTo(((object)(ObservationType)(ref type2)).ToString());
			break;
		}
		case 2:
			text = ((IDetailAdapter)alarmTreeTableNode.GetValue(_iColumn)).Details;
			text2 = ((IDetailAdapter)alarmTreeTableNode2.GetValue(_iColumn)).Details;
			num = text.CompareTo(text2);
			break;
		case 4:
			text = ((IAlarmClassAdapter)alarmTreeTableNode.GetValue(_iColumn)).Name;
			text2 = ((IAlarmClassAdapter)alarmTreeTableNode2.GetValue(_iColumn)).Name;
			num = text.CompareTo(text2);
			break;
		case 5:
			text = ((ITextListRowAdapter)alarmTreeTableNode.GetValue(_iColumn)).Default;
			text2 = ((ITextListRowAdapter)alarmTreeTableNode2.GetValue(_iColumn)).Default;
			num = text.CompareTo(text2);
			break;
		default:
		{
			IAlarmColumnLookup2 alarmColumnLookup = Utils.GetAlarmColumnLookup(alarmTreeTableNode.Alarm);
			int columnIndex = ((IAlarmColumnLookup)alarmColumnLookup).GetColumnIndex((AlarmProperty)7);
			int columnIndex2 = ((IAlarmColumnLookup)alarmColumnLookup).GetColumnIndex((AlarmProperty)8);
			int columnIndex3 = ((IAlarmColumnLookup)alarmColumnLookup).GetColumnIndex((AlarmProperty)9);
			int columnIndex4 = ((IAlarmColumnLookup)alarmColumnLookup).GetColumnIndex((AlarmProperty)10);
			if (_iColumn == columnIndex || _iColumn == columnIndex2 || _iColumn == columnIndex3 || _iColumn == columnIndex4 || _iColumn == 3 || _iColumn == 0)
			{
				text = (string)alarmTreeTableNode.GetValue(_iColumn);
				text2 = (string)alarmTreeTableNode2.GetValue(_iColumn);
				long result = 0L;
				long result2 = 0L;
				num = ((!long.TryParse(text, out result) || !long.TryParse(text2, out result2)) ? text.CompareTo(text2) : ((result >= result2) ? ((result > result2) ? 1 : 0) : (-1)));
			}
			break;
		}
		}
		if (!_bAscending)
		{
			num *= -1;
		}
		return num;
	}
}
