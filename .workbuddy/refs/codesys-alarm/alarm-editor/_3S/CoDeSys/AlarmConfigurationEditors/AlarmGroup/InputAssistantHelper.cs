using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup;

internal static class InputAssistantHelper
{
	internal static IInputAssistantCategory[] DeactivationExpressionInputAssistant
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

	internal static IInputAssistantCategory[] DeactivationExpressionIntelliSense
	{
		get
		{
			//IL_0014: Unknown result type (might be due to invalid IL or missing references)
			//IL_001e: Expected O, but got Unknown
			IInputAssistantCategory[] array = new IInputAssistantCategory[4];
			IVariablesInputAssistantCategory val = APEnvironment.CreateVariablesInputAssistantCategory();
			val.CallbackVariable = new AcceptVariableEventHandler(OnDeactivationVariableInputAssistantIntellisenseCallback);
			array[0] = (IInputAssistantCategory)val;
			array[1] = (IInputAssistantCategory)APEnvironment.CreatePOUsInputAssistantCategory();
			array[2] = (IInputAssistantCategory)APEnvironment.CreateSTImplementationKeywordsInputAssistantCategory();
			array[3] = (IInputAssistantCategory)APEnvironment.CreateConversionOperatorsInputAssistantCategory();
			return (IInputAssistantCategory[])(object)array;
		}
	}

	internal static IInputAssistantCategory[] DigitalObservationExpressionInputAssistant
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

	internal static IInputAssistantCategory[] DigitalObservationExpressionIntelliSense => DeactivationExpressionIntelliSense;

	internal static IInputAssistantCategory[] NumericLimitExpressionInputAssistant
	{
		get
		{
			//IL_0014: Unknown result type (might be due to invalid IL or missing references)
			//IL_001e: Expected O, but got Unknown
			IInputAssistantCategory[] array = new IInputAssistantCategory[1];
			IVariablesInputAssistantCategory val = APEnvironment.CreateVariablesInputAssistantCategory();
			val.CallbackVariable = new AcceptVariableEventHandler(OnNumericVariableInputAssistantCallback);
			array[0] = (IInputAssistantCategory)val;
			return (IInputAssistantCategory[])(object)array;
		}
	}

	internal static IInputAssistantCategory[] NumericLimitExpressionIntelliSense => DeactivationExpressionIntelliSense;

	internal static IInputAssistantCategory[] AnyTypeExpressionInputAssistant
	{
		get
		{
			//IL_0014: Unknown result type (might be due to invalid IL or missing references)
			//IL_001e: Expected O, but got Unknown
			IInputAssistantCategory[] array = new IInputAssistantCategory[1];
			IVariablesInputAssistantCategory val = APEnvironment.CreateVariablesInputAssistantCategory();
			val.CallbackVariable = new AcceptVariableEventHandler(OnAnyTypeVariableInputAssistantCallback);
			array[0] = (IInputAssistantCategory)val;
			return (IInputAssistantCategory[])(object)array;
		}
	}

	internal static IInputAssistantCategory[] AnyTypeExpressionIntelliSense
	{
		get
		{
			//IL_0014: Unknown result type (might be due to invalid IL or missing references)
			//IL_001e: Expected O, but got Unknown
			IInputAssistantCategory[] array = new IInputAssistantCategory[4];
			IVariablesInputAssistantCategory val = APEnvironment.CreateVariablesInputAssistantCategory();
			val.CallbackVariable = new AcceptVariableEventHandler(OnAnyTypeVariableInputAssistantIntellisenseCallback);
			array[0] = (IInputAssistantCategory)val;
			array[1] = (IInputAssistantCategory)APEnvironment.CreatePOUsInputAssistantCategory();
			array[2] = (IInputAssistantCategory)APEnvironment.CreateSTImplementationKeywordsInputAssistantCategory();
			array[3] = (IInputAssistantCategory)APEnvironment.CreateConversionOperatorsInputAssistantCategory();
			return (IInputAssistantCategory[])(object)array;
		}
	}

	internal static IInputAssistantCategory[] LatchVariableInputAssistant
	{
		get
		{
			//IL_0014: Unknown result type (might be due to invalid IL or missing references)
			//IL_001e: Expected O, but got Unknown
			IInputAssistantCategory[] array = new IInputAssistantCategory[1];
			IVariablesInputAssistantCategory val = APEnvironment.CreateVariablesInputAssistantCategory();
			val.CallbackVariable = new AcceptVariableEventHandler(OnLatchVariableInputAssistantCallback);
			array[0] = (IInputAssistantCategory)val;
			return (IInputAssistantCategory[])(object)array;
		}
	}

	internal static IInputAssistantCategory[] LatchVariableIntelliSense
	{
		get
		{
			//IL_0014: Unknown result type (might be due to invalid IL or missing references)
			//IL_001e: Expected O, but got Unknown
			IInputAssistantCategory[] array = new IInputAssistantCategory[4];
			IVariablesInputAssistantCategory val = APEnvironment.CreateVariablesInputAssistantCategory();
			val.CallbackVariable = new AcceptVariableEventHandler(OnLatchVariableInputAssistantIntellisenseCallback);
			array[0] = (IInputAssistantCategory)val;
			array[1] = (IInputAssistantCategory)APEnvironment.CreatePOUsInputAssistantCategory();
			array[2] = (IInputAssistantCategory)APEnvironment.CreateSTImplementationKeywordsInputAssistantCategory();
			array[3] = (IInputAssistantCategory)APEnvironment.CreateConversionOperatorsInputAssistantCategory();
			return (IInputAssistantCategory[])(object)array;
		}
	}

	private static bool OnDeactivationVariableInputAssistantCallback(IPreCompileContext pcc, ISignature signature, IVariable variable, ISignature signTopLevel, ISignature signCurrent)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_000c: Invalid comparison between Unknown and I4
		return (int)variable.Type.Class == 0;
	}

	private static bool OnLatchVariableInputAssistantCallback(IPreCompileContext pcc, ISignature signature, IVariable variable, ISignature signTopLevel, ISignature signCurrent)
	{
		return true;
	}

	private static bool OnDeactivationVariableInputAssistantIntellisenseCallback(IPreCompileContext pcc, ISignature signature, IVariable variable, ISignature signTopLevel, ISignature signCurrent)
	{
		if (variable.GetFlag((VarFlag)2097152) || variable.HasAttribute(CompileAttributes.ATTRIBUTE_PROPERTY))
		{
			return false;
		}
		return true;
	}

	private static bool OnLatchVariableInputAssistantIntellisenseCallback(IPreCompileContext pcc, ISignature signature, IVariable variable, ISignature signTopLevel, ISignature signCurrent)
	{
		if (variable.GetFlag((VarFlag)2097152) || variable.HasAttribute(CompileAttributes.ATTRIBUTE_PROPERTY))
		{
			return false;
		}
		return true;
	}

	private static bool OnAnyTypeVariableInputAssistantIntellisenseCallback(IPreCompileContext pcc, ISignature signature, IVariable variable, ISignature signTopLevel, ISignature signCurrent)
	{
		if (variable.GetFlag((VarFlag)2097152) || variable.HasAttribute(CompileAttributes.ATTRIBUTE_PROPERTY))
		{
			return false;
		}
		return true;
	}

	private static bool OnNumericVariableInputAssistantCallback(IPreCompileContext pcc, ISignature signature, IVariable variable, ISignature signTopLevel, ISignature signCurrent)
	{
		return true;
	}

	private static bool OnAnyTypeVariableInputAssistantCallback(IPreCompileContext pcc, ISignature signature, IVariable variable, ISignature signTopLevel, ISignature signCurrent)
	{
		return true;
	}
}
