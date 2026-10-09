using System;
using System.Collections.Generic;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.ProjectLocalization;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal class SFCTranslationCollector : ISFCElementVisitor
{
	private LList<string> _texts = new LList<string>();

	private ISFCImplementationObject _impl;

	private LocalizationContent _content;

	public IList<string> Result => _texts;

	public SFCTranslationCollector(ISFCImplementationObject impl, LocalizationContent content)
	{
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		_impl = impl;
		_content = content;
	}

	private void Process(ISFCElement element, ISFCAttribute attribute)
	{
		Add(attribute.Value.Value);
	}

	private void Process(ISFCAttribute attribute)
	{
		//IL_0033: Unknown result type (might be due to invalid IL or missing references)
		ISFCItem obj = _impl.FindItem(((ISFCItem)attribute).IdParent);
		ISFCElement val = (ISFCElement)(object)((obj is ISFCElement) ? obj : null);
		if (val != null && val.Comment.AttributeId == attribute.AttributeId)
		{
			if (((Enum)_content).HasFlag((Enum)(object)(LocalizationContent)8))
			{
				_texts.Add(attribute.Value.Value);
			}
		}
		else
		{
			Add(attribute.Value.Value);
		}
	}

	private void Add(string stText)
	{
		//IL_009a: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a1: Invalid comparison between Unknown and I4
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0023: Unknown result type (might be due to invalid IL or missing references)
		//IL_0024: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Invalid comparison between Unknown and I4
		//IL_0035: Unknown result type (might be due to invalid IL or missing references)
		//IL_0038: Invalid comparison between Unknown and I4
		//IL_0029: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Invalid comparison between Unknown and I4
		//IL_006e: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Unknown result type (might be due to invalid IL or missing references)
		//IL_003d: Invalid comparison between Unknown and I4
		//IL_002e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0031: Invalid comparison between Unknown and I4
		//IL_0042: Unknown result type (might be due to invalid IL or missing references)
		if (string.IsNullOrEmpty(stText))
		{
			return;
		}
		IScanner val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(stText, false, false, false, false);
		IToken val2 = default(IToken);
		while ((int)val.GetNext(ref val2) != 21)
		{
			TokenType type = val2.Type;
			if ((int)type <= 13)
			{
				if ((int)type != 9)
				{
					if ((int)type == 13 && ((Enum)_content).HasFlag((Enum)(object)(LocalizationContent)2))
					{
						_texts.Add(val.GetTokenText(val2));
					}
					continue;
				}
			}
			else if ((int)type != 17 && (int)type != 22)
			{
				continue;
			}
			if (((Enum)_content).HasFlag((Enum)(object)(LocalizationContent)4))
			{
				_texts.Add(val.GetTokenText(val2));
			}
		}
	}

	private void ProcessAttributes(ISFCElement element, params ISFCAttribute[] excludes)
	{
		LList<ISFCAttribute> lList = new LList<ISFCAttribute>();
		if (excludes != null)
		{
			lList.AddRange(excludes);
		}
		ISFCAttribute[] attributes = ((ISFCAttributeContainer)element).Attributes;
		foreach (ISFCAttribute val in attributes)
		{
			if (lList.IndexOf(val) < 0)
			{
				Process(val);
			}
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		if (sfcbranch.Parallel)
		{
			Process((ISFCElement)(object)sfcbranch, ((ISFCElement)sfcbranch).Name);
			ProcessAttributes((ISFCElement)(object)sfcbranch, ((ISFCElement)sfcbranch).Name);
		}
		else
		{
			ProcessAttributes((ISFCElement)(object)sfcbranch);
		}
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		Process((ISFCElement)(object)sfctrans, ((ISFCElement)sfctrans).Name);
		ProcessAttributes((ISFCElement)(object)sfctrans, ((ISFCElement)sfctrans).Name);
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		Process((ISFCElement)(object)sfcstep, ((ISFCElement)sfcstep).Name);
		ProcessAttributes((ISFCElement)(object)sfcstep, ((ISFCElement)sfcstep).Name);
		for (int i = 0; i < sfcstep.ActionCount; i++)
		{
			((ISFCElement)sfcstep.GetActionAssociation(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		Process((ISFCElement)(object)sfcaa, sfcaa.Qualifier);
		Process((ISFCElement)(object)sfcaa, ((ISFCElement)sfcaa).Name);
		ProcessAttributes((ISFCElement)(object)sfcaa, sfcaa.Qualifier, ((ISFCElement)sfcaa).Name);
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		Process((ISFCElement)(object)sfcjump, ((ISFCElement)sfcjump).Name);
		ProcessAttributes((ISFCElement)(object)sfcjump, ((ISFCElement)sfcjump).Name);
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		Process((ISFCElement)(object)sfcmacro, ((ISFCElement)sfcmacro).Name);
		ProcessAttributes((ISFCElement)(object)sfcmacro, ((ISFCElement)sfcmacro).Name);
		((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
	}
}
