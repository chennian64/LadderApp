using System;
using System.Collections;
using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;
using _3S.CoDeSys.AlarmConfigurationObjects.Refactoring;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.Refactoring;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{9EE2FB53-BA71-45d8-B2AD-EDFD743D1513}")]
[StorageVersion("3.4.3.0")]
internal sealed class CallNotifiable : AbstractNotifiable, ICallNotifiable, IAlarmNotifiable, IConfigurable, IAlarmNotifiable2, ISupportsRefactoringRenameOperation, ISupportsRefactoringRemoveOperation, ISupportsGenericRefactoringOperation, IHasExpression
{
	private static Hashtable s_SupportedTypes;

	[DefaultSerialization("FunctionblockInstance")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stFunctionblockInstance;

	[DefaultSerialization("AdditionalParameterStructure")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stAdditionalParameterStructure;

	[DefaultSerialization("StructureComponentAssignments")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ArrayList _structureComponentAssignments = new ArrayList();

	public string Name => Strings.CallNotifiable_Name;

	public string Details
	{
		get
		{
			//IL_000e: Unknown result type (might be due to invalid IL or missing references)
			if (string.IsNullOrEmpty(_stFunctionblockInstance))
			{
				throw new IncompleteConfigurationException((object)this);
			}
			return _stFunctionblockInstance;
		}
	}

	public string FunctionblockInstance
	{
		get
		{
			return _stFunctionblockInstance;
		}
		set
		{
			_stFunctionblockInstance = value;
		}
	}

	public string AdditionalParameterStructure
	{
		get
		{
			return _stAdditionalParameterStructure;
		}
		set
		{
			_stAdditionalParameterStructure = value;
		}
	}

	public IStructureComponentAssignment[] StructureComponents
	{
		get
		{
			//IL_002d: Unknown result type (might be due to invalid IL or missing references)
			//IL_0033: Expected O, but got Unknown
			IStructureComponentAssignment[] array = null;
			if (_structureComponentAssignments != null)
			{
				array = (IStructureComponentAssignment[])(object)new IStructureComponentAssignment[_structureComponentAssignments.Count];
				for (int i = 0; i < _structureComponentAssignments.Count; i++)
				{
					array[i] = (IStructureComponentAssignment)_structureComponentAssignments[i];
				}
			}
			return array;
		}
		set
		{
			_structureComponentAssignments.Clear();
			if (value != null)
			{
				_structureComponentAssignments.AddRange(value);
			}
		}
	}

	public IAlarmNotifiable NewInstance => (IAlarmNotifiable)(object)new CallNotifiable();

	static CallNotifiable()
	{
		s_SupportedTypes = new Hashtable();
		s_SupportedTypes.Add((object)(TypeClass)0, null);
		s_SupportedTypes.Add((object)(TypeClass)2, null);
		s_SupportedTypes.Add((object)(TypeClass)3, null);
		s_SupportedTypes.Add((object)(TypeClass)4, null);
		s_SupportedTypes.Add((object)(TypeClass)5, null);
		s_SupportedTypes.Add((object)(TypeClass)6, null);
		s_SupportedTypes.Add((object)(TypeClass)7, null);
		s_SupportedTypes.Add((object)(TypeClass)8, null);
		s_SupportedTypes.Add((object)(TypeClass)9, null);
		s_SupportedTypes.Add((object)(TypeClass)10, null);
		s_SupportedTypes.Add((object)(TypeClass)11, null);
		s_SupportedTypes.Add((object)(TypeClass)12, null);
		s_SupportedTypes.Add((object)(TypeClass)13, null);
		s_SupportedTypes.Add((object)(TypeClass)14, null);
		s_SupportedTypes.Add((object)(TypeClass)15, null);
		s_SupportedTypes.Add((object)(TypeClass)16, null);
		s_SupportedTypes.Add((object)(TypeClass)17, null);
		s_SupportedTypes.Add((object)(TypeClass)18, null);
		s_SupportedTypes.Add((object)(TypeClass)19, null);
		s_SupportedTypes.Add((object)(TypeClass)20, null);
		s_SupportedTypes.Add((object)(TypeClass)21, null);
		s_SupportedTypes.Add((object)(TypeClass)22, null);
		s_SupportedTypes.Add((object)(TypeClass)25, null);
		s_SupportedTypes.Add((object)(TypeClass)37, null);
	}

	public bool IsSupportedType(TypeClass type)
	{
		//IL_0005: Unknown result type (might be due to invalid IL or missing references)
		return s_SupportedTypes.ContainsKey(type);
	}

	public IStructureComponentAssignment[] CreateStructureComponentAssignments(ISignature signature)
	{
		//IL_0005: Unknown result type (might be due to invalid IL or missing references)
		//IL_000a: Invalid comparison between I4 and Unknown
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_006e: Unknown result type (might be due to invalid IL or missing references)
		int num = 0;
		if (103 == (int)signature.POUType)
		{
			num = signature.All.Length;
			IStructureComponentAssignment[] array = (IStructureComponentAssignment[])(object)new IStructureComponentAssignment[num];
			for (int i = 0; i < num; i++)
			{
				StructureComponentAssignment structureComponentAssignment = (StructureComponentAssignment)(object)(array[i] = (IStructureComponentAssignment)(object)new StructureComponentAssignment());
				structureComponentAssignment.LValue = signature.All[i].OrgName;
				structureComponentAssignment.RValue = string.Empty;
				if (signature.All[i].Type != null)
				{
					structureComponentAssignment.Type = signature.All[i].Type.Class;
				}
				structureComponentAssignment.Mandatory = signature.All[i].HasAttribute("AlarmManagerMandatoryParameter");
			}
			return array;
		}
		throw new InvalidPOUException(signature);
	}

	public SearchableTextBlock[] GetSearchableTextBlocks(EditorPosition tablePosition, int iIndex)
	{
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		//IL_004f: Expected O, but got Unknown
		//IL_0071: Unknown result type (might be due to invalid IL or missing references)
		//IL_0076: Unknown result type (might be due to invalid IL or missing references)
		//IL_0081: Unknown result type (might be due to invalid IL or missing references)
		List<SearchableTextBlock> list = new List<SearchableTextBlock>();
		if (!string.IsNullOrEmpty(_stFunctionblockInstance))
		{
			AlarmConfigurationChildObject.AddSearchableTextBlock(list, _stFunctionblockInstance, (EditorPosition)10, tablePosition);
		}
		if (_structureComponentAssignments != null && 0 < _structureComponentAssignments.Count)
		{
			for (int i = 0; i < _structureComponentAssignments.Count; i++)
			{
				IStructureComponentAssignment val = (IStructureComponentAssignment)_structureComponentAssignments[i];
				if (!string.IsNullOrEmpty(val.RValue))
				{
					int columnIndex = APEnvironment.AdditionalParameterStructureTableColumns.GetColumnIndex((AdditionalParameterStructureProperty)2);
					tablePosition = ((IEditorPositionCalculator)Utils.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)4, i, (byte)columnIndex);
					AlarmConfigurationChildObject.AddSearchableTextBlock(list, val.RValue, (EditorPosition)iIndex, tablePosition);
				}
			}
		}
		return list.ToArray();
	}

	public string GetContentString(EditorPosition position)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_000a: Invalid comparison between I8 and Unknown
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_0020: Unknown result type (might be due to invalid IL or missing references)
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0030: Invalid comparison between I4 and Unknown
		//IL_0053: Unknown result type (might be due to invalid IL or missing references)
		//IL_0058: Invalid comparison between I4 and Unknown
		//IL_0066: Unknown result type (might be due to invalid IL or missing references)
		string result = string.Empty;
		if (10 == (long)position)
		{
			result = _stFunctionblockInstance;
		}
		else
		{
			EmbeddedSubelement val = (EmbeddedSubelement)0;
			int num = 0;
			byte b = 0;
			if (((IEditorPositionCalculator)Utils.EditorPositionCalculator).DetermineEditorPosition(position, ref val, ref num, ref b) && 4 == (int)val && _structureComponentAssignments != null && 0 <= num && num < _structureComponentAssignments.Count && 2 == (int)APEnvironment.AdditionalParameterStructureTableColumns.GetProperty((int)b))
			{
				result = ((IStructureComponentAssignment)_structureComponentAssignments[num]).RValue;
			}
		}
		return result;
	}

	public IMessage Replace(EditorPosition position, short nPositionOffset, int nLength, string stReplacement)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_0004: Invalid comparison between Unknown and I8
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_0031: Unknown result type (might be due to invalid IL or missing references)
		//IL_0032: Invalid comparison between I4 and Unknown
		//IL_0055: Unknown result type (might be due to invalid IL or missing references)
		//IL_005a: Invalid comparison between I4 and Unknown
		//IL_0068: Unknown result type (might be due to invalid IL or missing references)
		//IL_006d: Unknown result type (might be due to invalid IL or missing references)
		if ((long)position == 10)
		{
			AlarmCommon.Replace(ref _stFunctionblockInstance, nPositionOffset, nLength, stReplacement);
		}
		else
		{
			EmbeddedSubelement val = (EmbeddedSubelement)0;
			int num = 0;
			byte b = 0;
			if (((IEditorPositionCalculator)Utils.EditorPositionCalculator).DetermineEditorPosition(position, ref val, ref num, ref b) && 4 == (int)val && _structureComponentAssignments != null && 0 <= num && num < _structureComponentAssignments.Count && 2 == (int)APEnvironment.AdditionalParameterStructureTableColumns.GetProperty((int)b))
			{
				IStructureComponentAssignment val2 = (IStructureComponentAssignment)_structureComponentAssignments[num];
				string stString = val2.RValue;
				AlarmCommon.Replace(ref stString, nPositionOffset, nLength, stReplacement);
				val2.RValue = stString;
			}
		}
		return null;
	}

	internal bool UsesAdditionalParameterStructure(ISignature signature)
	{
		if (string.IsNullOrEmpty(_stAdditionalParameterStructure))
		{
			return false;
		}
		return signature.OrgName.Equals(_stAdditionalParameterStructure, StringComparison.OrdinalIgnoreCase);
	}

	internal void UpdateAdditionalParameterStructure(ISignature oldSignature, ISignature newSignature)
	{
		Dictionary<string, string> dictionary = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
		IStructureComponentAssignment[] structureComponents = StructureComponents;
		if (structureComponents != null && structureComponents.Length != 0)
		{
			for (int i = 0; i < structureComponents.Length; i++)
			{
				if (!string.IsNullOrEmpty(structureComponents[i].RValue))
				{
					dictionary.Add(structureComponents[i].LValue, structureComponents[i].RValue);
				}
			}
		}
		structureComponents = CreateStructureComponentAssignments(newSignature);
		if (structureComponents != null && structureComponents.Length != 0)
		{
			for (int j = 0; j < structureComponents.Length; j++)
			{
				string value = null;
				if (dictionary.TryGetValue(structureComponents[j].LValue, out value))
				{
					structureComponents[j].RValue = value;
				}
			}
		}
		StructureComponents = structureComponents;
	}

	public bool IsSupportedExpression(IExpression expression)
	{
		return expression is ICompoAccessExpression;
	}

	public bool DeriveConfiguration(string stDetail)
	{
		IScanner val = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateScanner(stDetail, false, false, false, false);
		IParser obj = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateParser(val);
		IExpression obj2 = ((IParser2)((obj is IParser2) ? obj : null)).ParseExpression();
		ICompoAccessExpression val2 = (ICompoAccessExpression)(object)((obj2 is ICompoAccessExpression) ? obj2 : null);
		bool num = val2 != null;
		if (num)
		{
			_stFunctionblockInstance = stDetail;
		}
		return num;
	}

	public bool Rename(IRefactoringRenameOperation renameOperation, ICrossReferenceNode node)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Invalid comparison between I8 and Unknown
		//IL_002e: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0040: Unknown result type (might be due to invalid IL or missing references)
		//IL_004e: Unknown result type (might be due to invalid IL or missing references)
		//IL_004f: Invalid comparison between I4 and Unknown
		bool result = false;
		EditorPosition val = (EditorPosition)(((IMessage)node).Position & 0xFF);
		if (10 == (long)val)
		{
			_stFunctionblockInstance = AlarmCommon.Replace(_stFunctionblockInstance, renameOperation, node);
			result = true;
		}
		else
		{
			EmbeddedSubelement val2 = (EmbeddedSubelement)0;
			int index = 0;
			byte b = 0;
			val = (EditorPosition)((IMessage)node).Position;
			((IEditorPositionCalculator)Utils.EditorPositionCalculator).DetermineEditorPosition(val, ref val2, ref index, ref b);
			if (4 == (int)val2)
			{
				object obj = _structureComponentAssignments[index];
				object obj2 = ((obj is IStructureComponentAssignment) ? obj : null);
				((IStructureComponentAssignment)obj2).RValue = AlarmCommon.Replace(((IStructureComponentAssignment)obj2).RValue, renameOperation, node);
				result = true;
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
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Invalid comparison between I4 and Unknown
		bool flag = false;
		EmbeddedSubelement val = (EmbeddedSubelement)0;
		int num = 0;
		byte b = 0;
		EditorPosition val2 = (EditorPosition)((IMessage)node).Position;
		((IEditorPositionCalculator)Utils.EditorPositionCalculator).DetermineEditorPosition(val2, ref val, ref num, ref b);
		if (4 == (int)val && _structureComponentAssignments != null && num < _structureComponentAssignments.Count)
		{
			object obj = _structureComponentAssignments[num];
			IStructureComponentAssignment val3 = (IStructureComponentAssignment)((obj is IStructureComponentAssignment) ? obj : null);
			string rValue = val3.RValue;
			if (!string.IsNullOrEmpty(rValue))
			{
				flag = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, ((IMessage)node).Position, ref rValue);
			}
			if (flag)
			{
				val3.RValue = rValue;
			}
		}
		return flag;
	}

	public ICollection<string> DetermineExpressions()
	{
		List<string> list = (list = new List<string>());
		IStructureComponentAssignment[] structureComponents = StructureComponents;
		if (structureComponents != null && structureComponents.Length != 0)
		{
			for (int i = 0; i < structureComponents.Length; i++)
			{
				if (!string.IsNullOrEmpty(structureComponents[i].RValue))
				{
					list.Add(structureComponents[i].RValue);
				}
			}
		}
		return list;
	}
}
