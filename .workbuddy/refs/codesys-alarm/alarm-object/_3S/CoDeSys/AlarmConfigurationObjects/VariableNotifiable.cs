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

[TypeGuid("{B14E0A8D-1F21-4955-8506-D610D48C8878}")]
[StorageVersion("3.4.3.0")]
internal sealed class VariableNotifiable : AbstractNotifiable, IVariableNotifiable, IAlarmNotifiable, IConfigurable, IAlarmNotifiable2, ISupportsRefactoringRenameOperation, ISupportsRefactoringRemoveOperation, ISupportsGenericRefactoringOperation, IHasExpression
{
	[DefaultSerialization("LValue")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stLValue;

	[DefaultSerialization("RValue")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stRValue;

	public string Name => Strings.VariableNotifiable_Name;

	public string Details
	{
		get
		{
			//IL_001b: Unknown result type (might be due to invalid IL or missing references)
			if (string.IsNullOrEmpty(_stLValue) || string.IsNullOrEmpty(_stRValue))
			{
				throw new IncompleteConfigurationException((object)this);
			}
			StringBuilder stringBuilder = new StringBuilder();
			if (!string.IsNullOrEmpty(_stLValue))
			{
				stringBuilder.Append(_stLValue).Append(" ");
			}
			stringBuilder.Append(":=");
			if (!string.IsNullOrEmpty(_stRValue))
			{
				stringBuilder.Append(" ").Append(_stRValue);
			}
			return stringBuilder.ToString();
		}
	}

	public string LValue
	{
		get
		{
			return _stLValue;
		}
		set
		{
			_stLValue = value;
		}
	}

	public string RValue
	{
		get
		{
			return _stRValue;
		}
		set
		{
			_stRValue = value;
		}
	}

	public IAlarmNotifiable NewInstance => (IAlarmNotifiable)(object)new VariableNotifiable();

	public SearchableTextBlock[] GetSearchableTextBlocks(EditorPosition tablePosition, int iIndex)
	{
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0039: Unknown result type (might be due to invalid IL or missing references)
		List<SearchableTextBlock> list = new List<SearchableTextBlock>();
		if (!string.IsNullOrEmpty(_stLValue))
		{
			AlarmConfigurationChildObject.AddSearchableTextBlock(list, _stLValue, (EditorPosition)8, tablePosition);
		}
		if (!string.IsNullOrEmpty(_stRValue))
		{
			AlarmConfigurationChildObject.AddSearchableTextBlock(list, _stRValue, (EditorPosition)9, tablePosition);
		}
		return list.ToArray();
	}

	public string GetContentString(EditorPosition position)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_0009: Invalid comparison between Unknown and I8
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Invalid comparison between Unknown and I8
		string result = string.Empty;
		if ((long)position != 8)
		{
			if ((long)position == 9)
			{
				result = _stRValue;
			}
		}
		else
		{
			result = _stLValue;
		}
		return result;
	}

	public IMessage Replace(EditorPosition position, short nPositionOffset, int nLength, string stReplacement)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_0003: Invalid comparison between Unknown and I8
		//IL_0005: Unknown result type (might be due to invalid IL or missing references)
		//IL_0009: Invalid comparison between Unknown and I8
		if ((long)position != 8)
		{
			if ((long)position == 9)
			{
				AlarmCommon.Replace(ref _stRValue, nPositionOffset, nLength, stReplacement);
			}
		}
		else
		{
			AlarmCommon.Replace(ref _stLValue, nPositionOffset, nLength, stReplacement);
		}
		return null;
	}

	public bool Rename(IRefactoringRenameOperation renameOperation, ICrossReferenceNode node, byte byCol)
	{
		return false;
	}

	public bool IsSupportedExpression(IExpression expression)
	{
		return expression is IAssignmentExpression;
	}

	public bool DeriveConfiguration(string stDetail)
	{
		IScanner val = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateScanner(stDetail, false, false, false, false);
		IParser obj = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateParser(val);
		IExpression obj2 = ((IParser2)((obj is IParser2) ? obj : null)).ParseExpression();
		IAssignmentExpression val2 = (IAssignmentExpression)(object)((obj2 is IAssignmentExpression) ? obj2 : null);
		bool num = val2 != null;
		if (num)
		{
			_stLValue = ((IExprement)val2.LValue).ToString();
			_stRValue = ((IExprement)val2.RValue).ToString();
		}
		return num;
	}

	public bool Rename(IRefactoringRenameOperation renameOperation, ICrossReferenceNode node)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0013: Invalid comparison between I8 and Unknown
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0030: Invalid comparison between I8 and Unknown
		bool result = false;
		EditorPosition val = (EditorPosition)(((IMessage)node).Position & 0xFF);
		if (8 == (long)val)
		{
			_stLValue = AlarmCommon.Replace(_stLValue, renameOperation, node);
			result = true;
		}
		else if (9 == (long)val)
		{
			_stRValue = AlarmCommon.Replace(_stRValue, renameOperation, node);
			result = true;
		}
		return result;
	}

	public bool Remove(IRefactoringHelper3 refactoringHelper3, RefactoringExecutionPerformerEventArgs refactoringEvent, ICrossRefCollection crossReferences, Guid objectGuid, ICrossReferenceNode node, out bool bDeleteObject)
	{
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Invalid comparison between I8 and Unknown
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Invalid comparison between I8 and Unknown
		bool result = false;
		bDeleteObject = false;
		EditorPosition val = (EditorPosition)(((IMessage)node).Position & 0xFF);
		if (8 == (long)val)
		{
			bDeleteObject = true;
			result = true;
		}
		else if (9 == (long)val)
		{
			result = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, ((IMessage)node).Position, ref _stRValue);
		}
		return result;
	}

	public bool Refactor(IRefactoringHelper3 refactoringHelper3, RefactoringExecutionPerformerEventArgs refactoringEvent, ICrossRefCollection crossReferences, Guid objectGuid, ICrossReferenceNode node)
	{
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Invalid comparison between I8 and Unknown
		//IL_0040: Unknown result type (might be due to invalid IL or missing references)
		//IL_0041: Invalid comparison between I8 and Unknown
		bool result = false;
		EditorPosition val = (EditorPosition)(((IMessage)node).Position & 0xFF);
		if (8 == (long)val)
		{
			if (!string.IsNullOrEmpty(_stLValue))
			{
				result = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, ((IMessage)node).Position, ref _stLValue);
			}
		}
		else if (9 == (long)val && !string.IsNullOrEmpty(_stRValue))
		{
			result = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, ((IMessage)node).Position, ref _stRValue);
		}
		return result;
	}

	public ICollection<string> DetermineExpressions()
	{
		List<string> list = (list = new List<string>());
		if (!string.IsNullOrEmpty(_stLValue))
		{
			list.Add(_stLValue);
		}
		if (!string.IsNullOrEmpty(_stRValue))
		{
			list.Add(_stRValue);
		}
		return list;
	}
}
