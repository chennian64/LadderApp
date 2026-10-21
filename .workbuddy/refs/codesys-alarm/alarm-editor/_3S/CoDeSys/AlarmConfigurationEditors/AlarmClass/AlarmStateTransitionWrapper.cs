using System;
using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass;

internal sealed class AlarmStateTransitionWrapper : ICloneable
{
	private AlarmStateTransition _alarmStateTransition;

	private bool _bSelected;

	internal AlarmStateTransition AlarmStateTransition
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _alarmStateTransition;
		}
		set
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0002: Unknown result type (might be due to invalid IL or missing references)
			_alarmStateTransition = value;
		}
	}

	internal bool Selected
	{
		get
		{
			return _bSelected;
		}
		set
		{
			_bSelected = value;
		}
	}

	private AlarmStateTransitionWrapper()
	{
	}

	internal AlarmStateTransitionWrapper(AlarmStateTransition alarmStateTransition)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		_alarmStateTransition = alarmStateTransition;
	}

	public object Clone()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		return new AlarmStateTransitionWrapper
		{
			_alarmStateTransition = _alarmStateTransition,
			_bSelected = _bSelected
		};
	}
}
