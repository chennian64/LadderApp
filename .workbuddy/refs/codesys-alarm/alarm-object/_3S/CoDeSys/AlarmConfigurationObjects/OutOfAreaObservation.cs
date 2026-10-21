using System;
using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationObjects.Refactoring;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.Refactoring;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{361C8A6D-AD37-4853-BC6C-FAC83307B13A}")]
[StorageVersion("3.4.3.0")]
internal sealed class OutOfAreaObservation : AreaObservation, IOutOfAreaObservation, IAreaObservation, IHysteresisSupportingObservation, IExpressionObservation, IObservationType, IConfigurable, ISupportsRefactoringRenameOperation, ISupportsRefactoringRemoveOperation, ISupportsGenericRefactoringOperation
{
	public override string Name => Strings.OutOfAreaObservation_Name;

	public override ObservationType Type => (ObservationType)3;

	public override IObservationType NewInstance => (IObservationType)(object)new OutOfAreaObservation();

	protected override EditorPosition ExpressionPosition => (EditorPosition)113;

	protected override EditorPosition LowerBoundExpressionPosition => (EditorPosition)115;

	protected override EditorPosition UpperBoundExpressionPosition => (EditorPosition)117;

	protected override EditorPosition HysteresisExpressionPosition => (EditorPosition)118;

	public override SearchableTextBlock[] GetSearchableTextBlocks(EditorPosition tablePosition)
	{
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0057: Unknown result type (might be due to invalid IL or missing references)
		//IL_0074: Unknown result type (might be due to invalid IL or missing references)
		List<SearchableTextBlock> list = new List<SearchableTextBlock>();
		if (!string.IsNullOrEmpty(_stExpression))
		{
			AlarmConfigurationChildObject.AddSearchableTextBlock(list, _stExpression, (EditorPosition)113, tablePosition);
		}
		if (!string.IsNullOrEmpty(_stLowerBound))
		{
			AlarmConfigurationChildObject.AddSearchableTextBlock(list, _stLowerBound, (EditorPosition)115, tablePosition);
		}
		if (!string.IsNullOrEmpty(_stUpperBound))
		{
			AlarmConfigurationChildObject.AddSearchableTextBlock(list, _stUpperBound, (EditorPosition)117, tablePosition);
		}
		if (!string.IsNullOrEmpty(_stHysteresis))
		{
			AlarmConfigurationChildObject.AddSearchableTextBlock(list, _stHysteresis, (EditorPosition)118, tablePosition);
		}
		return list.ToArray();
	}

	public override string GetContentString(EditorPosition position)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_000a: Unknown result type (might be due to invalid IL or missing references)
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		//IL_000e: Invalid comparison between Unknown and I8
		string result = string.Empty;
		_003F val = position - 113;
		if ((long)val <= 5L)
		{
			switch ((uint)val)
			{
			case 0u:
				result = _stExpression;
				break;
			case 2u:
				result = _stLowerBound;
				break;
			case 4u:
				result = _stUpperBound;
				break;
			case 5u:
				result = _stHysteresis;
				break;
			}
		}
		return result;
	}

	public override IMessage Replace(long nPosition, EditorPosition position, short nPositionOffset, int nLength, string stReplacement, IMetaObject moAlarmGroup)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_0004: Unknown result type (might be due to invalid IL or missing references)
		//IL_0005: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Invalid comparison between Unknown and I8
		_003F val = position - 113;
		if ((long)val <= 5L)
		{
			switch ((uint)val)
			{
			case 0u:
				AlarmCommon.Replace(ref _stExpression, nPositionOffset, nLength, stReplacement);
				break;
			case 2u:
				AlarmCommon.Replace(ref _stLowerBound, nPositionOffset, nLength, stReplacement);
				break;
			case 4u:
				AlarmCommon.Replace(ref _stUpperBound, nPositionOffset, nLength, stReplacement);
				break;
			case 5u:
				AlarmCommon.Replace(ref _stHysteresis, nPositionOffset, nLength, stReplacement);
				break;
			}
		}
		return null;
	}

	public override string GetLanguageModelContribution(string stMessageGuidPragma, EditorPosition tablePosition)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		string alarmCondition = GetAlarmCondition(stMessageGuidPragma, tablePosition);
		return $"NOT ({alarmCondition})";
	}

	public override string GetHysteresisConsideringExpression(string stMessageGuidPragma, EditorPosition tablePosition)
	{
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_0020: Unknown result type (might be due to invalid IL or missing references)
		//IL_0029: Unknown result type (might be due to invalid IL or missing references)
		//IL_0032: Unknown result type (might be due to invalid IL or missing references)
		CheckIncompleteConfiguration();
		if (string.IsNullOrEmpty(_stHysteresis))
		{
			return null;
		}
		string expressionPragma = GetExpressionPragma(stMessageGuidPragma, tablePosition);
		string lowerBoundExpressionPragma = GetLowerBoundExpressionPragma(stMessageGuidPragma, tablePosition);
		string upperBoundExpressionPragma = GetUpperBoundExpressionPragma(stMessageGuidPragma, tablePosition);
		string hysteresisExpressionPragma = GetHysteresisExpressionPragma(stMessageGuidPragma, tablePosition);
		string lowerLimitHysteresisExpression = GetLowerLimitHysteresisExpression(expressionPragma, GetLowerBoundComparisonOperator(bInverse: false), hysteresisExpressionPragma, lowerBoundExpressionPragma, _stLowerBound);
		string upperLimitHysteresisExpression = GetUpperLimitHysteresisExpression(expressionPragma, GetUpperBoundComparisonOperator(bInverse: true), hysteresisExpressionPragma, upperBoundExpressionPragma, _stUpperBound);
		return $"({lowerLimitHysteresisExpression}) OR ({upperLimitHysteresisExpression})";
	}

	public bool Rename(IRefactoringRenameOperation renameOperation, ICrossReferenceNode node)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Invalid comparison between Unknown and I8
		bool result = false;
		EditorPosition val = (EditorPosition)(((IMessage)node).Position & 0xFF);
		_003F val2 = val - 113;
		if ((long)val2 <= 5L)
		{
			switch ((uint)val2)
			{
			case 0u:
				_stExpression = AlarmCommon.Replace(_stExpression, renameOperation, node);
				result = true;
				break;
			case 2u:
				_stLowerBound = AlarmCommon.Replace(_stLowerBound, renameOperation, node);
				result = true;
				break;
			case 4u:
				_stUpperBound = AlarmCommon.Replace(_stUpperBound, renameOperation, node);
				result = true;
				break;
			case 5u:
				_stHysteresis = AlarmCommon.Replace(_stHysteresis, renameOperation, node);
				result = true;
				break;
			}
		}
		return result;
	}

	public bool Rename(IRefactoringRenameOperation renameOperation, ICrossReferenceNode node, byte byCol)
	{
		return false;
	}

	public bool Remove(IRefactoringHelper3 refactoringHelper3, RefactoringExecutionPerformerEventArgs refactoringEvent, ICrossRefCollection crossReferences, Guid objectGuid, ICrossReferenceNode node, out bool bDeleteObject)
	{
		bDeleteObject = false;
		return Refactor(refactoringHelper3, refactoringEvent, crossReferences, objectGuid, node);
	}

	public bool Refactor(IRefactoringHelper3 refactoringHelper3, RefactoringExecutionPerformerEventArgs refactoringEvent, ICrossRefCollection crossReferences, Guid objectGuid, ICrossReferenceNode node)
	{
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_001b: Invalid comparison between Unknown and I8
		bool result = false;
		long position = ((IMessage)node).Position;
		EditorPosition val = (EditorPosition)(position & 0xFF);
		_003F val2 = val - 113;
		if ((long)val2 <= 5L)
		{
			switch ((uint)val2)
			{
			case 0u:
				if (!string.IsNullOrEmpty(_stExpression))
				{
					result = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, position, ref _stExpression);
				}
				break;
			case 2u:
				if (!string.IsNullOrEmpty(_stLowerBound))
				{
					result = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, position, ref _stLowerBound);
				}
				break;
			case 4u:
				if (!string.IsNullOrEmpty(_stUpperBound))
				{
					result = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, position, ref _stUpperBound);
				}
				break;
			case 5u:
				if (!string.IsNullOrEmpty(_stHysteresis))
				{
					result = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, position, ref _stHysteresis);
				}
				break;
			}
		}
		return result;
	}
}
