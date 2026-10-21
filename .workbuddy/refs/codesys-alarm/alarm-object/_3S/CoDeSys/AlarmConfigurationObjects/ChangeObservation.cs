using System;
using System.Collections.Generic;
using System.Text;
using _3S.CoDeSys.AlarmConfigurationObjects.Refactoring;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.Refactoring;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{597943F6-9F0B-4518-B4AC-B9F1E54E821C}")]
[StorageVersion("3.4.3.0")]
internal sealed class ChangeObservation : ExpressionObservation, IChangeObservation, IExpressionObservation, IObservationType, IConfigurable, IExpressionObservation2, ISupportsRefactoringRenameOperation, ISupportsRefactoringRemoveOperation, ISupportsGenericRefactoringOperation, ISupportSimpleCsvExport, ISupportSimpleCsvImport
{
	public override string Name => Strings.ChangeObservation_Name;

	public override string Details => GetAlarmCondition(null, (EditorPosition)0);

	public override ObservationType Type => (ObservationType)5;

	public override IObservationType NewInstance => (IObservationType)(object)new ChangeObservation();

	public override Operator[] SupportedOperators => null;

	public override SearchableTextBlock[] GetSearchableTextBlocks(EditorPosition tablePosition)
	{
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		List<SearchableTextBlock> list = new List<SearchableTextBlock>();
		if (!string.IsNullOrEmpty(_stExpression))
		{
			AlarmConfigurationChildObject.AddSearchableTextBlock(list, _stExpression, (EditorPosition)125, tablePosition);
		}
		return list.ToArray();
	}

	public override string GetContentString(EditorPosition position)
	{
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		//IL_0004: Invalid comparison between I8 and Unknown
		if (125 == (long)position)
		{
			return _stExpression;
		}
		return string.Empty;
	}

	public override IMessage Replace(long nPosition, EditorPosition position, short nPositionOffset, int nLength, string stReplacement, IMetaObject moAlarmGroup)
	{
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		//IL_0004: Invalid comparison between I8 and Unknown
		if (125 == (long)position)
		{
			AlarmCommon.Replace(ref _stExpression, nPositionOffset, nLength, stReplacement);
		}
		return null;
	}

	protected override string GetAlarmCondition(string stMessageGuidPragma, EditorPosition tablePosition)
	{
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		if (string.IsNullOrEmpty(_stExpression))
		{
			throw new IncompleteConfigurationException((object)this, (EditorPosition)125);
		}
		return _stExpression;
	}

	public override string GetLanguageModelContribution(string stMessageGuidPragma, EditorPosition tablePosition)
	{
		return _stExpression;
	}

	public bool DeriveExpression(string stExpression)
	{
		_stExpression = stExpression;
		return true;
	}

	public bool Rename(IRefactoringRenameOperation renameOperation, ICrossReferenceNode node)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Invalid comparison between I8 and Unknown
		bool result = false;
		EditorPosition val = (EditorPosition)(((IMessage)node).Position & 0xFF);
		if (125 == (long)val)
		{
			_stExpression = AlarmCommon.Replace(_stExpression, renameOperation, node);
			result = true;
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
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Invalid comparison between I8 and Unknown
		bool result = false;
		long position = ((IMessage)node).Position;
		EditorPosition val = (EditorPosition)(position & 0xFF);
		if (125 == (long)val && !string.IsNullOrEmpty(_stExpression))
		{
			result = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, position, ref _stExpression);
		}
		return result;
	}

	public string GetCsvSnippet(string stDelimiter, int iCountColumns)
	{
		StringBuilder stringBuilder = new StringBuilder();
		int iAppendCounter = 0;
		iAppendCounter = AlarmCommon.AppendToStringBuilder(stringBuilder, _stExpression, iAppendCounter);
		for (int i = iAppendCounter; i < iCountColumns; i++)
		{
			stringBuilder.Append(stDelimiter);
		}
		return stringBuilder.ToString();
	}

	public ICollection<IMessage> FillFromCsv(string[] stCsvData, int iRow, int iColumn)
	{
		List<IMessage> list = new List<IMessage>();
		CheckRequiredColumnsAvailable(stCsvData, list, iRow, iColumn, 1);
		int num = 0;
		if (num < stCsvData.Length)
		{
			_stExpression = stCsvData[num];
			num++;
		}
		CheckForUnusedDetailColumns(stCsvData, list, iRow, iColumn, num);
		if (list.Count == 0)
		{
			return null;
		}
		return list;
	}
}
