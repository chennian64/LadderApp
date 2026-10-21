using System;
using System.Collections;
using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;
using _3S.CoDeSys.AlarmConfigurationObjects.Refactoring;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.Refactoring;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{1AA8B1D5-5E2A-4113-936F-DE0EC0B5C6F0}")]
[StorageVersion("3.4.3.0")]
internal sealed class AlarmNotificationAction : GenericObject2, IAlarmNotificationAction, IUpdateableGuids, ISupportsRefactoringRenameOperation, ISupportsRefactoringRemoveOperation, ISupportsGenericRefactoringOperation, IHasExpression
{
	[DefaultSerialization("Notifiable")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private IAlarmNotifiable _executable;

	[DefaultSerialization("StateGraph")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private IAlarmStateGraph _stateGraph;

	[DefaultSerialization("RelevantTransitions")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Hashtable _relevantTransitions = new Hashtable();

	[DefaultSerialization("Deactivation")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stDeactivation;

	public IAlarmNotifiable Executable
	{
		get
		{
			return _executable;
		}
		set
		{
			_executable = value;
		}
	}

	public IAlarmStateGraph StateGraph => _stateGraph;

	public string Deactivation
	{
		get
		{
			return _stDeactivation;
		}
		set
		{
			_stDeactivation = value;
		}
	}

	public AlarmNotificationAction()
	{
	}

	internal AlarmNotificationAction(IAlarmStateGraph stateGraph)
	{
		_stateGraph = stateGraph;
	}

	public void AddRelevantTransition(AlarmStateTransition alarmStateTransition)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		if (!_relevantTransitions.ContainsKey(alarmStateTransition))
		{
			_relevantTransitions.Add(alarmStateTransition, alarmStateTransition);
		}
	}

	public void RemoveRelevantTransition(AlarmStateTransition alarmStateTransition)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		if (_relevantTransitions.ContainsKey(alarmStateTransition))
		{
			_relevantTransitions.Remove(alarmStateTransition);
		}
	}

	public bool IsRelevantTransition(AlarmStateTransition alarmStateTransition)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		return _relevantTransitions.ContainsKey(alarmStateTransition);
	}

	public IMessage Replace(AlarmNotificationActionProperty prop, EditorPosition position, short nPositionOffset, int nLength, string stReplacement)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_0004: Invalid comparison between Unknown and I4
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Invalid comparison between Unknown and I4
		//IL_002a: Unknown result type (might be due to invalid IL or missing references)
		IMessage result = null;
		if ((int)prop != 2)
		{
			if ((int)prop == 3)
			{
				AlarmCommon.Replace(ref _stDeactivation, nPositionOffset, nLength, stReplacement);
			}
		}
		else if (_executable != null)
		{
			result = _executable.Replace(position, nPositionOffset, nLength, stReplacement);
		}
		return result;
	}

	public void UpdateGuids()
	{
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		if (_executable != null && _executable is IUpdateableGuids)
		{
			((IUpdateableGuids)_executable).UpdateGuids();
		}
	}

	public bool Rename(IRefactoringRenameOperation renameOperation, ICrossReferenceNode node)
	{
		return false;
	}

	public bool Rename(IRefactoringRenameOperation renameOperation, ICrossReferenceNode node, byte byCol)
	{
		APEnvironment.AlarmNotificationTableColumns.Initialize(_stateGraph.Transitions.Length);
		if (byCol == APEnvironment.AlarmNotificationTableColumns.GetColumnIndex((AlarmNotificationActionProperty)3))
		{
			_stDeactivation = AlarmCommon.Replace(_stDeactivation, renameOperation, node);
			return true;
		}
		return false;
	}

	public bool Remove(IRefactoringHelper3 refactoringHelper3, RefactoringExecutionPerformerEventArgs refactoringEvent, ICrossRefCollection crossReferences, Guid objectGuid, ICrossReferenceNode node, out bool bDeleteObject)
	{
		bDeleteObject = false;
		return Refactor(refactoringHelper3, refactoringEvent, crossReferences, objectGuid, node);
	}

	public bool Refactor(IRefactoringHelper3 refactoringHelper3, RefactoringExecutionPerformerEventArgs refactoringEvent, ICrossRefCollection crossReferences, Guid objectGuid, ICrossReferenceNode node)
	{
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		bool flag = false;
		EmbeddedSubelement val = (EmbeddedSubelement)0;
		int num = 0;
		byte b = 0;
		EditorPosition val2 = (EditorPosition)((IMessage)node).Position;
		((IEditorPositionCalculator)Utils.EditorPositionCalculator).DetermineEditorPosition(val2, ref val, ref num, ref b);
		APEnvironment.AlarmNotificationTableColumns.Initialize(_stateGraph.Transitions.Length);
		if (b == APEnvironment.AlarmNotificationTableColumns.GetColumnIndex((AlarmNotificationActionProperty)3))
		{
			string stDeactivation = _stDeactivation;
			long position = ((IMessage)node).Position;
			if (!string.IsNullOrEmpty(stDeactivation))
			{
				flag = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, position, ref stDeactivation);
			}
			if (flag)
			{
				_stDeactivation = stDeactivation;
			}
		}
		return flag;
	}

	public ICollection<string> DetermineExpressions()
	{
		List<string> list = new List<string>();
		if (_executable is IHasExpression hasExpression)
		{
			list.AddRange(hasExpression.DetermineExpressions());
		}
		if (!string.IsNullOrEmpty(_stDeactivation))
		{
			list.Add(_stDeactivation);
		}
		return list;
	}
}
