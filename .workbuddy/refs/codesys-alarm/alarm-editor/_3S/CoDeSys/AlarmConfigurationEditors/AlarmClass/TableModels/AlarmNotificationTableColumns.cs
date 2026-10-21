using System;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;

[TypeGuid("{E7BE8F18-120D-4370-A6EA-F8D10E8AA4A3}")]
internal sealed class AlarmNotificationTableColumns : IAlarmNotificationActionColumnLookup
{
	internal const int COLIDX_ACTION = 0;

	internal const int COLIDX_DEACTIVATE = -1;

	private int _iColDeactivate;

	private int _iColDetails;

	private bool _bInitialized;

	public void Initialize(int iCountAlarmStateTransitions)
	{
		_iColDetails = iCountAlarmStateTransitions + 1;
		_iColDeactivate = iCountAlarmStateTransitions + 2;
		_bInitialized = true;
	}

	public int GetColumnIndex(AlarmNotificationActionProperty prop)
	{
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_0029: Expected I4, but got Unknown
		if (!_bInitialized)
		{
			throw new InvalidOperationException("IAlarmNotificationActionColumnLookup: Call method Initialize before calling method GetColumnIndex");
		}
		int num = 0;
		return (prop - 1) switch
		{
			0 => 0, 
			1 => _iColDetails, 
			2 => _iColDeactivate, 
			_ => -1, 
		};
	}

	public AlarmNotificationActionProperty GetProperty(int iColumnIndex)
	{
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		//IL_0033: Unknown result type (might be due to invalid IL or missing references)
		if (!_bInitialized)
		{
			throw new InvalidOperationException("IAlarmNotificationActionColumnLookup: Call method Initialize before calling method GetProperty");
		}
		AlarmNotificationActionProperty result = (AlarmNotificationActionProperty)0;
		if (iColumnIndex == 0)
		{
			result = (AlarmNotificationActionProperty)1;
		}
		else if (iColumnIndex == _iColDetails)
		{
			result = (AlarmNotificationActionProperty)2;
		}
		else if (iColumnIndex == _iColDeactivate)
		{
			result = (AlarmNotificationActionProperty)3;
		}
		return result;
	}
}
