#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{34EC8F59-E7F5-49ca-9CB3-12A62137035F}")]
public class QualifierInputAssistantCategory : IInputAssistantCategory2, IInputAssistantCategory
{
	private string _stName;

	public string Name
	{
		get
		{
			return _stName;
		}
		set
		{
			_stName = value;
		}
	}

	public bool EnableWithArguments => false;

	public bool Sorted => false;

	public bool EnableStructuredView => false;

	public QualifierInputAssistantCategory()
	{
		_stName = Strings.GetString("InputAssistantCategory.Qualifiers.Name");
	}

	public bool GetFlag(CategoryFlags cfFlag)
	{
		return false;
	}

	public void SetFlag(CategoryFlags cfFlag, bool bSetTrue)
	{
	}

	public bool IsEmpty(int nProjectHandle, Guid objectGuid)
	{
		IInputAssistantItem[] items = GetItems(bStructuredView: false, nProjectHandle, objectGuid);
		if (items == null || items.Length == 0)
		{
			return true;
		}
		return false;
	}

	public IInputAssistantItem[] GetItems(bool bStructuredView, int nProjectHandle, Guid objectGuid)
	{
		//IL_00dd: Unknown result type (might be due to invalid IL or missing references)
		LList<IInputAssistantItem> lList = new LList<IInputAssistantItem>();
		IPreCompileContext val = null;
		((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignature(objectGuid, ref val);
		IPrecompileScope obj = val.CreatePrecompileScope(objectGuid);
		IPrecompileScope2 val2 = (IPrecompileScope2)(object)((obj is IPrecompileScope2) ? obj : null);
		string text = "SFCActionControl";
		if (val2 != null && !Common.UseSimpleLibraryHandling && APEnvironment.ObjectMgr.GetMetaObjectStub(nProjectHandle, objectGuid).GetProperty(SFCProperty.Guid) is SFCProperty sFCProperty && !string.IsNullOrEmpty(sFCProperty.LibNamespace))
		{
			text = sFCProperty.LibNamespace + ".SFCActionControl";
		}
		IExpression val3 = null;
		IScanner val4 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(text, false, false, false, false);
		IParser obj2 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val4);
		Debug.Assert(obj2 != null);
		val3 = ((IParser2)((obj2 is IParser2) ? obj2 : null)).ParseExpression();
		if (val3 != null)
		{
			ISignature val5 = val2.FindSignatureGlobal(val3);
			if (val5 != null)
			{
				IVariable[] allInputs = val5.AllInputs;
				foreach (IVariable val6 in allInputs)
				{
					if ((int)val6.Type.Class == 0 && !VisibilityUtil.IsHiddenVariable(val5, val6, (GUIHidingFlags)4611686018427387904L))
					{
						string text2 = val6.OrgName;
						if (text2.Equals("S0", StringComparison.CurrentCultureIgnoreCase))
						{
							text2 = "S";
						}
						else if (text2.Equals("R0", StringComparison.CurrentCultureIgnoreCase))
						{
							text2 = "R";
						}
						lList.Add((IInputAssistantItem)(object)new SimpleInputAssistantItem(text2, null));
					}
				}
			}
		}
		IInputAssistantItem[] result = null;
		if (lList.Count > 0)
		{
			result = lList.ToArray();
		}
		return result;
	}
}
