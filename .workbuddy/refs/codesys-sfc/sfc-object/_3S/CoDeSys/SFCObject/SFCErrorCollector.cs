#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal class SFCErrorCollector : ISFCElementVisitor
{
	private LStringBuilder _sb = new LStringBuilder();

	private LStringBuilder _sbWarnings = new LStringBuilder();

	private LDictionaryCI<ISFCAttribute> _labels = new LDictionaryCI<ISFCAttribute>();

	private LList<ISFCJump> _jumps = new LList<ISFCJump>();

	private LList<ISFCStep> _initSteps = new LList<ISFCStep>();

	private LDictionaryCI<ISFCStep> _steps = new LDictionaryCI<ISFCStep>();

	private LDictionaryCI<ISFCActionAssociation> _actions = new LDictionaryCI<ISFCActionAssociation>();

	private LDictionaryCI<ISFCAttribute> _stepActions = new LDictionaryCI<ISFCAttribute>();

	private LDictionaryCI<ISFCActionAssociation> _actionVars = new LDictionaryCI<ISFCActionAssociation>();

	private ISFCImplementationObject _impl;

	private bool _bFirst = true;

	private bool _bTransitionElement = true;

	private bool _bStepElement = true;

	private bool _bFirstInBranch;

	private bool _bParallel;

	private string _stPou;

	private IMetaObject _owner;

	private int _iElement;

	private ISFCSegment _currentSegment;

	private LList<ISFCTransition> _reparableTransitionsCase1 = new LList<ISFCTransition>();

	private LList<ISFCStep> _reparableStepsCase2 = new LList<ISFCStep>();

	private LList<ISFCStep> _reparableStepsCase3 = new LList<ISFCStep>();

	public string Errors => _sb.ToString();

	public string Warnings => _sbWarnings.ToString();

	public ISFCTransition[] ReparableTransitions => _reparableTransitionsCase1.ToArray();

	public ISFCStep[] ReparableSteps => _reparableStepsCase2.ToArray();

	public ISFCStep[] ReparableStepsCase3 => _reparableStepsCase3.ToArray();

	public SFCErrorCollector(ISFCImplementationObject impl, string stPOU, IMetaObject owner)
	{
		_impl = impl;
		_stPou = Common.GetIdentifier(stPOU);
		_owner = owner;
	}

	public void CheckForGlobalErrors()
	{
		if (_owner != null)
		{
			LDictionaryCI<string> lDictionaryCI = new LDictionaryCI<string>();
			SFCStepLabelCollector sFCStepLabelCollector = new SFCStepLabelCollector(_owner.Name, lDictionaryCI);
			((ISFCElement)_impl.Root).Accept((ISFCElementVisitor)(object)sFCStepLabelCollector);
			Guid[] subObjectGuids = _owner.SubObjectGuids;
			foreach (Guid guid in subObjectGuids)
			{
				IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(_owner.ProjectHandle, guid);
				Type[] embeddedObjectTypes = metaObjectStub.EmbeddedObjectTypes;
				for (int j = 0; j < embeddedObjectTypes.Length; j++)
				{
					if (!typeof(ISFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[j]))
					{
						continue;
					}
					IEmbeddedObject obj = APEnvironment.ObjectMgr.GetObjectToRead(_owner.ProjectHandle, guid).Object.EmbeddedObjects[j];
					IEmbeddedObject obj2 = ((obj is ISFCImplementationObject) ? obj : null);
					LDictionaryCI<string> lDictionaryCI2 = new LDictionaryCI<string>();
					sFCStepLabelCollector = new SFCStepLabelCollector(metaObjectStub.Name, lDictionaryCI2);
					((ISFCElement)((ISFCImplementationObject)obj2).Root).Accept((ISFCElementVisitor)(object)sFCStepLabelCollector);
					foreach (KeyValuePair<string, string> item in lDictionaryCI2)
					{
						if (lDictionaryCI.ContainsKey(item.Key))
						{
							_sb.Append(Common.GetErrorPragma("Error.StepConflictInAction", _impl.IDVOID, metaObjectStub.Name, item.Key, lDictionaryCI[item.Key]));
						}
						else
						{
							lDictionaryCI.Add(item.Key, item.Value);
						}
					}
					break;
				}
			}
		}
		if (_bFirst)
		{
			_sb.Append(Common.GetWarningPragma("Warning.EmptySFC", _impl.IDVOID));
		}
		if (!_bFirst)
		{
			if (_initSteps.Count <= 0)
			{
				_sb.Append(Common.GetErrorPragma("Error.NoInitStep", _impl.IDVOID));
			}
			else
			{
				for (int k = 1; k < _initSteps.Count; k++)
				{
					ISFCStep val = _initSteps[k];
					if (val != null)
					{
						_sb.Append(Common.GetErrorPragma("Error.MultipleInitSteps", ((ISFCItem)val).Id));
					}
				}
			}
		}
		foreach (ISFCJump jump in _jumps)
		{
			if (!_labels.ContainsKey(Common.GetIdentifier(((ISFCElement)jump).Name)))
			{
				_sb.Append(Common.GetErrorPragma("Error.UndefinedLabel", ((ISFCItem)jump).Id, ((ISFCElement)jump).Name.Value.Value));
			}
		}
	}

	private void ProcessLabelElement(ISFCElement element)
	{
		//IL_0036: Unknown result type (might be due to invalid IL or missing references)
		Debug.Assert(element != null);
		ISFCAttribute val = null;
		if (element is ISFCStep)
		{
			val = element.Name;
		}
		else if (element is ISFCMacro)
		{
			val = element.Name;
		}
		else if (element is ISFCBranch && ((ISFCBranch)element).Parallel)
		{
			val = element.Name;
		}
		if (val == null)
		{
			return;
		}
		string identifier = Common.GetIdentifier(val);
		if (identifier.Length > 0)
		{
			if (_labels.ContainsKey(identifier))
			{
				_sb.Append(Common.GetErrorPragma("Error.LabelAlreadyDefined", ((ISFCItem)element).Id, val.Value.Value));
			}
			else
			{
				_labels[identifier] = val;
			}
		}
	}

	private void ProcessStepTransitionElement(ISFCElement element)
	{
		Debug.Assert(element != null);
		if (Common.IsStepElement(element))
		{
			if (!_bTransitionElement)
			{
				if (_bFirstInBranch)
				{
					_sb.Append(Common.GetErrorPragma("Error.AlternativeNeedsTransition", ((ISFCItem)element).Id));
				}
				else
				{
					_sb.Append(Common.GetErrorPragma("Error.StepNeedsTransition", ((ISFCItem)element).Id));
				}
			}
		}
		else if (!_bStepElement)
		{
			if (_bFirstInBranch)
			{
				_sb.Append(Common.GetErrorPragma("Error.SimultaneousNeedsStep", ((ISFCItem)element).Id));
			}
			else
			{
				_sb.Append(Common.GetErrorPragma("Error.TransitionNeedsStep", ((ISFCItem)element).Id));
			}
		}
	}

	private void SetCurrenElementType(ISFCElement element)
	{
		Debug.Assert(element != null);
		_bStepElement = Common.IsStepElement(element);
		_bTransitionElement = Common.IsTransitionElement(element);
	}

	private void ProcessStep(ISFCStep step)
	{
		Debug.Assert(step != null);
		if (step.InitStep)
		{
			_initSteps.Add(step);
			if (_bParallel)
			{
				_sb.Append(Common.GetErrorPragma("Error.InitStepNotInParallelBranch", ((ISFCItem)step).Id));
			}
		}
	}

	private void ProcessJump(ISFCJump jump)
	{
		Debug.Assert(jump != null);
		_jumps.Add(jump);
		ISFCElement element = _impl.GetElement(_impl.FindItem(((ISFCItem)jump).IdParent));
		ISFCContainer val = (ISFCContainer)(object)((element is ISFCContainer) ? element : null);
		if (val != null && _iElement >= 0 && _iElement < val.Count - 1)
		{
			_sb.Append(Common.GetErrorPragma("Error.JumpOnlyAtEndOfBranch", ((ISFCItem)jump).Id));
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		if (_bFirst && !sfcbranch.Parallel)
		{
			_sb.Append(Common.GetErrorPragma("Error.HasToStartWithStep", ((ISFCItem)sfcbranch).Id));
		}
		CheckIdentifier(((ISFCElement)sfcbranch).Name, bAllowEmpty: true);
		_bFirst = false;
		ISFCSegment currentSegment = _currentSegment;
		ProcessLabelElement((ISFCElement)(object)sfcbranch);
		ProcessStepTransitionElement((ISFCElement)(object)sfcbranch);
		bool bParallel = _bParallel;
		_bParallel = bParallel || sfcbranch.Parallel;
		_bStepElement = !sfcbranch.Parallel;
		_bTransitionElement = !_bStepElement;
		bool flag = false;
		bool flag2 = false;
		bool flag3 = false;
		ISFCStep val = null;
		int iElement = _iElement;
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			_iElement = i;
			bool bStepElement = _bStepElement;
			bool bTransitionElement = _bTransitionElement;
			_bFirstInBranch = true;
			ISFCSegment segment = sfcbranch.GetSegment(i);
			((ISFCElement)segment).Accept((ISFCElementVisitor)(object)this);
			if (segment.ElementCount > 0)
			{
				if (sfcbranch.Parallel)
				{
					if (!_bStepElement)
					{
						ISFCElement element = (ISFCElement)(object)segment.GetElement(segment.ElementCount - 1);
						_sb.Append(Common.GetErrorPragma("Error.SimultaneousNeedsStep", ((ISFCItem)element).Id));
						if (element is ISFCBranch && !((ISFCBranch)((element is ISFCBranch) ? element : null)).Parallel)
						{
							ISFCBranch val2 = (ISFCBranch)(object)((element is ISFCBranch) ? element : null);
							if (val2.SegmentCount > 1)
							{
								ISFCSegment segment2 = val2.GetSegment(0);
								ISFCSegment segment3 = val2.GetSegment(val2.SegmentCount - 1);
								bool flag4 = false;
								for (int j = 1; j < val2.SegmentCount - 1; j++)
								{
									ISFCSegment segment4 = val2.GetSegment(j);
									if (!(segment4.GetElement(segment4.ElementCount - 1) is ISFCJump))
									{
										flag4 = true;
										break;
									}
								}
								ISFCSegmentElement element2 = segment2.GetElement(segment2.ElementCount - 1);
								ISFCStep val3 = (ISFCStep)(object)((element2 is ISFCStep) ? element2 : null);
								ISFCSegmentElement element3 = segment3.GetElement(segment3.ElementCount - 1);
								ISFCJump val4 = (ISFCJump)(object)((element3 is ISFCJump) ? element3 : null);
								if (val3 != null && val4 != null && !flag4 && segment2.ElementCount > 1)
								{
									_reparableStepsCase2.Add(val3);
								}
							}
						}
					}
				}
				else
				{
					ISFCElement element4 = (ISFCElement)(object)segment.GetElement(segment.ElementCount - 1);
					if (!_bTransitionElement && !(element4 is ISFCJump))
					{
						_sb.Append(Common.GetErrorPragma("Error.AlternativeNeedsTransition", ((ISFCItem)element4).Id));
						if (i == 0)
						{
							flag = true;
						}
					}
					if (!(element4 is ISFCJump) && i > 0 && i < sfcbranch.SegmentCount - 2)
					{
						flag3 = true;
					}
					if (element4 is ISFCJump && i == sfcbranch.SegmentCount - 1)
					{
						flag2 = true;
					}
					if (element4 is ISFCStep && i == 0 && segment.ElementCount > 1)
					{
						val = (ISFCStep)(object)((element4 is ISFCStep) ? element4 : null);
					}
				}
			}
			_bStepElement = bStepElement;
			_bTransitionElement = bTransitionElement;
		}
		_bParallel = bParallel;
		_bFirstInBranch = false;
		_iElement = iElement;
		if (flag && flag2 && !flag3 && currentSegment.ElementCount > _iElement + 1)
		{
			ISFCElement element5 = (ISFCElement)(object)currentSegment.GetElement(_iElement + 1);
			if (element5 is ISFCTransition)
			{
				_reparableTransitionsCase1.Add((ISFCTransition)(object)((element5 is ISFCTransition) ? element5 : null));
			}
			else if (element5 is ISFCBranch && !((ISFCBranch)((element5 is ISFCBranch) ? element5 : null)).Parallel && val != null)
			{
				_reparableStepsCase3.Add(val);
			}
		}
		SetCurrenElementType((ISFCElement)(object)sfcbranch);
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		if (_bFirst)
		{
			_sb.Append(Common.GetErrorPragma("Error.HasToStartWithStep", ((ISFCItem)sfctrans).Id));
		}
		ProcessStepTransitionElement((ISFCElement)(object)sfctrans);
		SetCurrenElementType((ISFCElement)(object)sfctrans);
		_bFirst = false;
		_bFirstInBranch = false;
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		int iElement = _iElement;
		if (_bFirst)
		{
			SFCFinalElementFinder sFCFinalElementFinder = new SFCFinalElementFinder();
			((ISFCElement)sfcsegment).Accept((ISFCElementVisitor)(object)sFCFinalElementFinder);
			ISFCElement lastElement = sFCFinalElementFinder.LastElement;
			if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)2, (ushort)1, (ushort)1))
			{
				if (!(lastElement is ISFCJump) && lastElement != null)
				{
					_sbWarnings.Append(Common.GetWarningPragma("Warning.LastElementNoJump", ((ISFCItem)lastElement).Id));
				}
			}
			else if (lastElement != null)
			{
				SFCVirtualJumpFinder sFCVirtualJumpFinder = new SFCVirtualJumpFinder();
				lastElement.Accept((ISFCElementVisitor)(object)sFCVirtualJumpFinder);
				if (!sFCVirtualJumpFinder.IsJump)
				{
					_sbWarnings.Append(Common.GetWarningPragma("Warning.LastElementNoJump", ((ISFCItem)lastElement).Id));
				}
			}
		}
		_currentSegment = sfcsegment;
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			_iElement = i;
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
		}
		_iElement = iElement;
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		string text = CheckIdentifier(((ISFCElement)sfcstep).Name, bAllowEmpty: false);
		string text2 = CheckIdentifier(sfcstep.MainAction, bAllowEmpty: true);
		if (!string.IsNullOrEmpty(text2) && !_stepActions.ContainsKey(text2))
		{
			_stepActions[text2] = sfcstep.MainAction;
		}
		if (!string.IsNullOrEmpty(text2) && _steps.ContainsKey(text2))
		{
			_sb.Append(Common.GetErrorPragma("Error.ActionStepConflict", ((ISFCItem)sfcstep.MainAction).Id, text2));
		}
		text2 = CheckIdentifier(sfcstep.EntryAction, bAllowEmpty: true);
		if (!string.IsNullOrEmpty(text2) && !_stepActions.ContainsKey(text2))
		{
			_stepActions[text2] = sfcstep.EntryAction;
		}
		if (!string.IsNullOrEmpty(text2) && _steps.ContainsKey(text2))
		{
			_sb.Append(Common.GetErrorPragma("Error.ActionStepConflict", ((ISFCItem)sfcstep.EntryAction).Id, text2));
		}
		text2 = CheckIdentifier(sfcstep.ExitAction, bAllowEmpty: true);
		if (!string.IsNullOrEmpty(text2) && !_stepActions.ContainsKey(text2))
		{
			_stepActions[text2] = sfcstep.ExitAction;
		}
		if (!string.IsNullOrEmpty(text2) && _steps.ContainsKey(text2))
		{
			_sb.Append(Common.GetErrorPragma("Error.ActionStepConflict", ((ISFCItem)sfcstep.ExitAction).Id, text2));
		}
		if (text != null)
		{
			if (_actions.ContainsKey(text))
			{
				ISFCActionAssociation val = _actions[text];
				_sb.Append(Common.GetErrorPragma("Error.ActionStepConflict", ((ISFCItem)val).Id, text));
			}
			else if (_stepActions.ContainsKey(text))
			{
				ISFCAttribute val2 = _stepActions[text];
				_sb.Append(Common.GetErrorPragma("Error.ActionStepConflict", ((ISFCItem)val2).Id, text));
			}
			else if (_actionVars.ContainsKey(text))
			{
				ISFCActionAssociation val3 = _actionVars[text];
				_sb.Append(Common.GetErrorPragma("Error.ActionVarStepConflict", ((ISFCItem)val3).Id, text));
			}
			else if (!_steps.ContainsKey(text))
			{
				_steps[text] = sfcstep;
			}
		}
		ProcessLabelElement((ISFCElement)(object)sfcstep);
		ProcessStep(sfcstep);
		ProcessStepTransitionElement((ISFCElement)(object)sfcstep);
		SetCurrenElementType((ISFCElement)(object)sfcstep);
		for (int i = 0; i < sfcstep.ActionCount; i++)
		{
			((ISFCElement)sfcstep.GetActionAssociation(i)).Accept((ISFCElementVisitor)(object)this);
		}
		_bFirst = false;
		_bFirstInBranch = false;
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		string text = CheckIdentifier(((ISFCElement)sfcaa).Name, bAllowEmpty: false);
		new LStringBuilder();
		if (text == null)
		{
			return;
		}
		string variableName = ((ISFCElement)sfcaa).VariableName;
		if (_steps.ContainsKey(text))
		{
			_sb.Append(Common.GetErrorPragma("Error.ActionStepConflict", ((ISFCItem)sfcaa).Id, text));
			return;
		}
		if (_steps.ContainsKey(variableName))
		{
			_sb.Append(Common.GetErrorPragma("Error.ActionVarStepConflict", ((ISFCItem)sfcaa).Id, variableName));
			return;
		}
		ISFCActionAssociation value = null;
		if (_actions.TryGetValue(text, out value))
		{
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)8, (ushort)0))
			{
				string value2 = ((ISFCElement)value).Symbol.Value.Value;
				string value3 = ((ISFCElement)sfcaa).Symbol.Value.Value;
				if (value2 != value3)
				{
					_sbWarnings.Append(Common.GetWarningPragma("Warning.InconsistentAccessRights", ((ISFCItem)value).Id, text, ((ISFCElement)value).Symbol.Value.SymbolicValue));
					_sbWarnings.Append(Common.GetWarningPragma("Warning.InconsistentAccessRights", ((ISFCItem)sfcaa).Id, text, ((ISFCElement)sfcaa).Symbol.Value.SymbolicValue));
				}
			}
		}
		else
		{
			_actions[text] = sfcaa;
		}
		if (!_actionVars.ContainsKey(variableName))
		{
			_actionVars[variableName] = sfcaa;
		}
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		CheckIdentifier(((ISFCElement)sfcjump).Name, bAllowEmpty: false);
		if (_bFirst)
		{
			_sb.Append(Common.GetErrorPragma("Error.HasToStartWithStep", ((ISFCItem)sfcjump).Id));
		}
		ProcessJump(sfcjump);
		ProcessStepTransitionElement((ISFCElement)(object)sfcjump);
		SetCurrenElementType((ISFCElement)(object)sfcjump);
		_bFirst = false;
		_bFirstInBranch = false;
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		CheckIdentifier(((ISFCElement)sfcmacro).Name, bAllowEmpty: false);
		ProcessLabelElement((ISFCElement)(object)sfcmacro);
		ISFCSegment segment = sfcmacro.GetSegment();
		if (segment.ElementCount <= 0)
		{
			_sbWarnings.Append(Common.GetWarningPragma("Warning.EmptyMacro", ((ISFCItem)sfcmacro).Id, ((ISFCElement)sfcmacro).Name.Value.Value));
		}
		((ISFCElement)segment).Accept((ISFCElementVisitor)(object)this);
	}

	protected string CheckIdentifier(ISFCAttribute attribute, bool bAllowEmpty)
	{
		//IL_0040: Unknown result type (might be due to invalid IL or missing references)
		//IL_0054: Unknown result type (might be due to invalid IL or missing references)
		//IL_005b: Invalid comparison between Unknown and I4
		string result = null;
		IScanner val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(attribute.Value.Value, false, false, false, false);
		val.AllowMultipleUnderlines = true;
		IParser obj = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val);
		Debug.Assert(obj != null);
		IExpression val2 = obj.ParseOperand();
		IToken val3 = default(IToken);
		val.GetNext(ref val3);
		if (val2 == null && bAllowEmpty)
		{
			return result;
		}
		if (val2 != null && (int)val3.Type == 21 && (val2 is IVariableExpression || val2 is ICompoAccessExpression || val2 is ICallExpression || val2 is IIndexAccessExpression || val2 is IGlobalScopeExpression))
		{
			result = attribute.Value.Value.Trim();
		}
		else
		{
			ISFCElement element = _impl.GetElement((ISFCItem)(object)attribute);
			_sb.Append(Common.GetErrorPragma("Error.StepMacroLabelNoIdentifier", ((ISFCItem)element).Id, Common.EscapeIdentifier(attribute.Value.Value)));
		}
		return result;
	}
}
