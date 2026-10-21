using System;
using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.InputAssistant;

internal sealed class InputAssistantHelper : IInputAssistantCategoriesProvider
{
	private Dictionary<string, ISignature> _signatures;

	internal static IInputAssistantCategory[] VariableNotifiableLValueCategory
	{
		get
		{
			//IL_0014: Unknown result type (might be due to invalid IL or missing references)
			//IL_001e: Expected O, but got Unknown
			IInputAssistantCategory[] array = new IInputAssistantCategory[2];
			IVariablesInputAssistantCategory val = APEnvironment.CreateVariablesInputAssistantCategory();
			val.CallbackVariable = new AcceptVariableEventHandler(OnVariableNotifiableLValueInputAssistantCallback);
			array[0] = (IInputAssistantCategory)val;
			array[1] = (IInputAssistantCategory)APEnvironment.CreatePOUsInputAssistantCategory();
			return (IInputAssistantCategory[])(object)array;
		}
	}

	internal static IInputAssistantCategory[] GeneralExpressionRValueCategory
	{
		get
		{
			//IL_0014: Unknown result type (might be due to invalid IL or missing references)
			//IL_001e: Expected O, but got Unknown
			IInputAssistantCategory[] array = new IInputAssistantCategory[4];
			IVariablesInputAssistantCategory val = APEnvironment.CreateVariablesInputAssistantCategory();
			val.CallbackVariable = new AcceptVariableEventHandler(OnVariableNotifiableRValueInputAssistantCallback);
			array[0] = (IInputAssistantCategory)val;
			array[1] = (IInputAssistantCategory)APEnvironment.CreatePOUsInputAssistantCategory();
			array[2] = (IInputAssistantCategory)APEnvironment.CreateSTImplementationKeywordsInputAssistantCategory();
			array[3] = (IInputAssistantCategory)APEnvironment.CreateConversionOperatorsInputAssistantCategory();
			return (IInputAssistantCategory[])(object)array;
		}
	}

	internal IInputAssistantCategory[] CallNotifiableFBInstanceCategory
	{
		get
		{
			//IL_0014: Unknown result type (might be due to invalid IL or missing references)
			//IL_001e: Expected O, but got Unknown
			IInputAssistantCategory[] array = new IInputAssistantCategory[1];
			IVariablesInputAssistantCategory val = APEnvironment.CreateVariablesInputAssistantCategory();
			val.CallbackVariable = new AcceptVariableEventHandler(OnCallNotifiableFBInstanceInputAssistantCallback);
			array[0] = (IInputAssistantCategory)val;
			return (IInputAssistantCategory[])(object)array;
		}
	}

	internal static IInputAssistantCategory[] CallNotifiableFBInstanceIntelliSenseCategory => GeneralExpressionRValueCategory;

	internal static IInputAssistantCategory[] DeactivationVariableCategory
	{
		get
		{
			//IL_0014: Unknown result type (might be due to invalid IL or missing references)
			//IL_001e: Expected O, but got Unknown
			IInputAssistantCategory[] array = new IInputAssistantCategory[1];
			IVariablesInputAssistantCategory val = APEnvironment.CreateVariablesInputAssistantCategory();
			val.CallbackVariable = new AcceptVariableEventHandler(OnDeactivationVariableInputAssistantCallback);
			array[0] = (IInputAssistantCategory)val;
			return (IInputAssistantCategory[])(object)array;
		}
	}

	internal static IInputAssistantCategory[] DeactivationVariableIntelliSenseCategory => GeneralExpressionRValueCategory;

	internal static IInputAssistantCategory[] AdditionalParameterStructureAssignmentCategory => GeneralExpressionRValueCategory;

	internal static IInputAssistantCategory[] AdditionalParameterStructureAssignmentIntelliSenseCategory => GeneralExpressionRValueCategory;

	public IInputAssistantCategory[] GetCategories(object distingguishingObject)
	{
		IInputAssistantCategory[] result = null;
		if (distingguishingObject is ICallNotifiable)
		{
			result = CallNotifiableFBInstanceCategory;
		}
		else if (distingguishingObject is IVariableNotifiable)
		{
			result = GeneralExpressionRValueCategory;
		}
		return result;
	}

	internal static IInputAssistantCategory[] GetVariableNotifiableRValueCategory(IAlarmClassObjectModel alarmClassObjectModel)
	{
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_001e: Expected O, but got Unknown
		IInputAssistantCategory[] array = new IInputAssistantCategory[5];
		IVariablesInputAssistantCategory val = APEnvironment.CreateVariablesInputAssistantCategory();
		val.CallbackVariable = new AcceptVariableEventHandler(OnVariableNotifiableRValueInputAssistantCallback);
		array[0] = (IInputAssistantCategory)val;
		array[1] = (IInputAssistantCategory)APEnvironment.CreatePOUsInputAssistantCategory();
		array[2] = (IInputAssistantCategory)APEnvironment.CreateSTImplementationKeywordsInputAssistantCategory();
		array[3] = (IInputAssistantCategory)APEnvironment.CreateConversionOperatorsInputAssistantCategory();
		array[4] = new VariableNotifiableRValueCategory(alarmClassObjectModel);
		return (IInputAssistantCategory[])(object)array;
	}

	internal static IInputAssistantCategory[] GetVariableNotifiableIntelliSenseCategory(IAlarmClassObjectModel alarmClassObjectModel)
	{
		return GetVariableNotifiableRValueCategory(alarmClassObjectModel);
	}

	internal void FunctionblockInstanceLaunchInputAssistant()
	{
		_signatures = null;
	}

	private static bool OnVariableNotifiableLValueInputAssistantCallback(IPreCompileContext pcc, ISignature signature, IVariable variable, ISignature signTopLevel, ISignature signCurrent)
	{
		if (variable.GetFlag((VarFlag)2097152) || variable.GetFlag((VarFlag)64) || variable.HasAttribute(CompileAttributes.ATTRIBUTE_PROPERTY))
		{
			return false;
		}
		return true;
	}

	private static bool OnVariableNotifiableRValueInputAssistantCallback(IPreCompileContext pcc, ISignature signature, IVariable variable, ISignature signTopLevel, ISignature signCurrent)
	{
		if (variable.GetFlag((VarFlag)2097152) || variable.HasAttribute(CompileAttributes.ATTRIBUTE_PROPERTY))
		{
			return false;
		}
		return true;
	}

	private bool OnCallNotifiableFBInstanceInputAssistantCallback(IPreCompileContext pcc, ISignature signature, IVariable variable, ISignature signTopLevel, ISignature signCurrent)
	{
		int num = 0;
		if (_signatures == null)
		{
			ISignature[] array = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).AllPrecompiledSignatures(true, true);
			_signatures = new Dictionary<string, ISignature>(StringComparer.OrdinalIgnoreCase);
			if (array != null)
			{
				for (num = 0; num < array.Length; num++)
				{
					if (!_signatures.ContainsKey(array[num].OrgName))
					{
						_signatures.Add(array[num].OrgName, array[num]);
					}
				}
			}
		}
		if (variable.GetFlag((VarFlag)2097152) || variable.HasAttribute(CompileAttributes.ATTRIBUTE_PROPERTY))
		{
			return false;
		}
		IExpression baseExpression = null;
		if (ImplementsIAlarmNotifiable(((object)variable.Type).ToString(), out baseExpression))
		{
			return true;
		}
		while (baseExpression != null)
		{
			ISignature value = null;
			if (!_signatures.TryGetValue(((IExprement)baseExpression).ToString(), out value))
			{
				break;
			}
			if (ImplementsIAlarmNotifiable(((IExprement)baseExpression).ToString(), out baseExpression))
			{
				return true;
			}
		}
		return false;
	}

	private static bool OnDeactivationVariableInputAssistantCallback(IPreCompileContext pcc, ISignature signature, IVariable variable, ISignature signTopLevel, ISignature signCurrent)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_000c: Invalid comparison between Unknown and I4
		return (int)variable.Type.Class == 0;
	}

	private bool ImplementsIAlarmNotifiable(string stType, out IExpression baseExpression)
	{
		baseExpression = null;
		ISignature value = null;
		string[] array = stType.Split('.');
		stType = array[array.Length - 1];
		if (!_signatures.TryGetValue(stType, out value))
		{
			return false;
		}
		ISignature2 val = (ISignature2)(object)((value is ISignature2) ? value : null);
		baseExpression = val.BaseExpression;
		bool flag = false;
		if (val.InterfaceExpressions != null && val.InterfaceExpressions.Length != 0)
		{
			int num = 0;
			while (!flag && num < val.InterfaceExpressions.Length)
			{
				string[] array2 = ((IExprement)val.InterfaceExpressions[num]).ToString().Split('.');
				if ("IAlarmNotifiable".Equals(array2[array2.Length - 1], StringComparison.OrdinalIgnoreCase))
				{
					flag = true;
				}
				else
				{
					num++;
				}
			}
		}
		return flag;
	}
}
