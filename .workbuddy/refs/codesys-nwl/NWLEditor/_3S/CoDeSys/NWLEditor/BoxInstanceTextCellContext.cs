using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.NWLEditor;

public class BoxInstanceTextCellContext : TextCellContext
{
	private ICompiledType _filteredBoxType;

	public override IInputAssistantCategory[] InputAssistantCategories
	{
		get
		{
			//IL_0028: Unknown result type (might be due to invalid IL or missing references)
			//IL_0032: Expected O, but got Unknown
			//IL_003a: Unknown result type (might be due to invalid IL or missing references)
			//IL_0044: Expected O, but got Unknown
			IInputAssistantCategory[] array = new IInputAssistantCategory[1];
			IInstanceCallsInputAssistantCategory val = APEnvironment.CreateInstanceCallsInputAssistantCategory();
			((IInputAssistantCategory)val).Name = Strings.Instances;
			((IInputAssistantCategory2)val).SetFlag((CategoryFlags)32, false);
			val.CallbackSubSignature = new AcceptSubSignatureEventHandler(OnInputAssistantInstanceCallsAcceptSubSignature);
			val.CallbackVariable = new AcceptVariableEventHandler(OnInputAssistantInstanceCallsAcceptVariable);
			array[0] = (IInputAssistantCategory)val;
			return (IInputAssistantCategory[])(object)array;
		}
	}

	public override bool bInputAssistant => true;

	public ICompiledType FilteredBoxType
	{
		get
		{
			return _filteredBoxType;
		}
		set
		{
			_filteredBoxType = value;
		}
	}

	private bool OnInputAssistantInstanceCallsAcceptSubSignature(IPreCompileContext pcc, ISignature signature, ISignature signSub)
	{
		return false;
	}

	private bool OnInputAssistantInstanceCallsAcceptVariable(IPreCompileContext pcc, ISignature signature, IVariable variable, ISignature signTopLevel, ISignature signCurrent)
	{
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Invalid comparison between Unknown and I4
		if (_filteredBoxType != null)
		{
			IType type = variable.Type;
			ICompiledType2 val = (ICompiledType2)(object)((type is ICompiledType2) ? type : null);
			if (val != null)
			{
				if ((int)((IType)val).Class == 26)
				{
					IType @base = ((IArrayType)((val is IArrayType) ? val : null)).Base;
					val = (ICompiledType2)(object)((@base is ICompiledType2) ? @base : null);
				}
				if (((ICompiledType)val).IsEqual(_filteredBoxType))
				{
					return true;
				}
				return false;
			}
		}
		return true;
	}
}
