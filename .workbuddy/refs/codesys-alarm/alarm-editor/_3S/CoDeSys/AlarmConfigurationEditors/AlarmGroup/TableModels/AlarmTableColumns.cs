using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;

[TypeGuid("{FDCE1223-B984-4551-AD46-105D30116832}")]
internal sealed class AlarmTableColumns : IAlarmColumnLookup2, IAlarmColumnLookup
{
	internal const int COLIDX_ID = 0;

	internal const int COLIDX_OBSERVATION_TYPE = 1;

	internal const int COLIDX_DETAILS = 2;

	internal const int COLIDX_DEACTIVATION = 3;

	internal const int COLIDX_ALARM_CLASS = 4;

	internal const int COLIDX_MESSAGE = 5;

	private int _iCountMessageColumns = 1;

	private int _iCountLatchVariables = 2;

	public int CountMessageColumns => _iCountMessageColumns;

	public int CountLatchVariables => _iCountLatchVariables;

	public int GetColumnIndex(AlarmProperty prop)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_0004: Unknown result type (might be due to invalid IL or missing references)
		//IL_0032: Expected I4, but got Unknown
		//IL_0087: Unknown result type (might be due to invalid IL or missing references)
		//IL_0088: Invalid comparison between I4 and Unknown
		//IL_008a: Unknown result type (might be due to invalid IL or missing references)
		//IL_008d: Invalid comparison between Unknown and I4
		//IL_0099: Unknown result type (might be due to invalid IL or missing references)
		//IL_009a: Unknown result type (might be due to invalid IL or missing references)
		//IL_009d: Unknown result type (might be due to invalid IL or missing references)
		//IL_009f: Expected I4, but got Unknown
		int num = 0;
		switch (prop - 1)
		{
		case 0:
			return 0;
		case 1:
			return 1;
		case 2:
			return 2;
		case 3:
			return 3;
		case 4:
			return 4;
		case 5:
			return 5;
		case 6:
			return 5 + _iCountMessageColumns;
		case 7:
			return 5 + _iCountMessageColumns + 1;
		case 8:
			return 5 + _iCountMessageColumns + 2;
		case 9:
			return 5 + _iCountMessageColumns + 1 + _iCountLatchVariables;
		default:
			if (11 <= (int)prop && (int)prop <= 18)
			{
				return 5 + _iCountMessageColumns + 3 + prop - 11;
			}
			return -1;
		}
	}

	public AlarmProperty GetProperty(int iColumnIndex)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0023: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		//IL_002b: Unknown result type (might be due to invalid IL or missing references)
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0033: Unknown result type (might be due to invalid IL or missing references)
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		//IL_0091: Unknown result type (might be due to invalid IL or missing references)
		//IL_0071: Unknown result type (might be due to invalid IL or missing references)
		//IL_0079: Unknown result type (might be due to invalid IL or missing references)
		//IL_0082: Unknown result type (might be due to invalid IL or missing references)
		//IL_0090: Unknown result type (might be due to invalid IL or missing references)
		//IL_008c: Unknown result type (might be due to invalid IL or missing references)
		AlarmProperty val = (AlarmProperty)0;
		switch (iColumnIndex)
		{
		case 0:
			return (AlarmProperty)1;
		case 1:
			return (AlarmProperty)2;
		case 2:
			return (AlarmProperty)3;
		case 3:
			return (AlarmProperty)4;
		case 4:
			return (AlarmProperty)5;
		case 5:
			return (AlarmProperty)6;
		default:
		{
			int num = 5 + _iCountMessageColumns;
			int num2 = 5 + _iCountMessageColumns + 1;
			int num3 = 5 + _iCountMessageColumns + 2;
			int num4 = 5 + _iCountMessageColumns + 1 + _iCountLatchVariables;
			if (iColumnIndex == num)
			{
				return (AlarmProperty)7;
			}
			if (iColumnIndex == num2)
			{
				return (AlarmProperty)8;
			}
			if (iColumnIndex == num3)
			{
				return (AlarmProperty)9;
			}
			if (iColumnIndex == num4)
			{
				return (AlarmProperty)10;
			}
			return (AlarmProperty)0;
		}
		}
	}

	public void Initialize(int iCountMessageColumns, int iCountLatchVariables)
	{
		_iCountMessageColumns = iCountMessageColumns;
		_iCountLatchVariables = iCountLatchVariables;
	}

	public bool IsLatchVariable(int iColumnIndex, out int iWhichLatchVariable)
	{
		iWhichLatchVariable = -1;
		bool result = false;
		int num = 5 + _iCountMessageColumns + 1;
		int num2 = 5 + _iCountMessageColumns + _iCountLatchVariables;
		if (num <= iColumnIndex && iColumnIndex <= num2)
		{
			result = true;
			iWhichLatchVariable = 1 + iColumnIndex - num;
		}
		return result;
	}

	public bool IsMessageColumn(int iColumnIndex, out int iWhichMessage)
	{
		iWhichMessage = -1;
		bool result = false;
		if (5 < iColumnIndex && iColumnIndex < 5 + _iCountMessageColumns)
		{
			result = true;
			iWhichMessage = 1 + iColumnIndex - 5;
		}
		return result;
	}
}
