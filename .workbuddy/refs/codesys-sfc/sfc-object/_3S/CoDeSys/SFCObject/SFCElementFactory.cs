using System;
using System.Drawing;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{BAB5042C-F193-4f33-8783-01175F3B3267}")]
public class SFCElementFactory : ISFCElementFactory2, ISFCElementFactory
{
	public ISFCElement[] ClassElements => new LList<ISFCElement>
	{
		(ISFCElement)(object)CreateStep(),
		(ISFCElement)(object)CreateTransition(),
		(ISFCElement)(object)CreateJump(),
		(ISFCElement)(object)CreateMacro(),
		(ISFCElement)(object)CreateBranch(),
		(ISFCElement)(object)CreateActionAssociation()
	}.ToArray();

	public ISFCElement Create(Type type)
	{
		if (typeof(ISFCStep).IsAssignableFrom(type))
		{
			return (ISFCElement)(object)CreateStep();
		}
		if (typeof(ISFCTransition).IsAssignableFrom(type))
		{
			return (ISFCElement)(object)CreateTransition();
		}
		if (typeof(ISFCJump).IsAssignableFrom(type))
		{
			return (ISFCElement)(object)CreateJump();
		}
		if (typeof(ISFCMacro).IsAssignableFrom(type))
		{
			return (ISFCElement)(object)CreateMacro();
		}
		if (typeof(ISFCBranch).IsAssignableFrom(type))
		{
			return (ISFCElement)(object)CreateBranch();
		}
		if (typeof(ISFCSegment).IsAssignableFrom(type))
		{
			return (ISFCElement)(object)CreateSegment();
		}
		if (typeof(ISFCActionAssociation).IsAssignableFrom(type))
		{
			return (ISFCElement)(object)CreateActionAssociation();
		}
		return null;
	}

	public ISFCActionAssociation CreateActionAssociation()
	{
		ISFCElement obj = AddAttribuesTo(new SFCActionAssociation());
		return (ISFCActionAssociation)(object)((obj is ISFCActionAssociation) ? obj : null);
	}

	public ISFCStep CreateStep()
	{
		ISFCElement obj = AddAttribuesTo(new SFCStep());
		return (ISFCStep)(object)((obj is ISFCStep) ? obj : null);
	}

	public ISFCTransition CreateTransition()
	{
		ISFCElement obj = AddAttribuesTo(new SFCTransition());
		return (ISFCTransition)(object)((obj is ISFCTransition) ? obj : null);
	}

	public ISFCJump CreateJump()
	{
		ISFCElement obj = AddAttribuesTo(new SFCJump());
		return (ISFCJump)(object)((obj is ISFCJump) ? obj : null);
	}

	public ISFCMacro CreateMacro()
	{
		ISFCElement obj = AddAttribuesTo(new SFCMacro());
		return (ISFCMacro)(object)((obj is ISFCMacro) ? obj : null);
	}

	public ISFCBranch CreateBranch()
	{
		ISFCElement obj = AddAttribuesTo(new SFCBranch());
		return (ISFCBranch)(object)((obj is ISFCBranch) ? obj : null);
	}

	public ISFCSegment CreateSegment()
	{
		ISFCElement obj = AddAttribuesTo(new SFCSegment());
		return (ISFCSegment)(object)((obj is ISFCSegment) ? obj : null);
	}

	public static ISFCElement AddAttribuesTo(SFCElement element)
	{
		foreach (ISFCAttributeFactory sFCAttributeFactory in APEnvironment.SFCAttributeFactories)
		{
			element.AddAttributes(sFCAttributeFactory.CreateAttributes(((object)element).GetType()));
		}
		return (ISFCElement)(object)element;
	}

	public string GetElementClassKey(ISFCElement element)
	{
		if (element is ISFCStep)
		{
			return "Step";
		}
		if (element is ISFCTransition)
		{
			return "Transition";
		}
		if (element is ISFCJump)
		{
			return "Jump";
		}
		if (element is ISFCBranch)
		{
			return "Branch";
		}
		if (element is ISFCMacro)
		{
			return "Macro";
		}
		if (element is ISFCActionAssociation)
		{
			return "ActionAssociation";
		}
		return null;
	}

	public string GetElementClassName(ISFCElement element)
	{
		if (element is ISFCStep)
		{
			return Strings.GetString("ClassName.Step");
		}
		if (element is ISFCTransition)
		{
			return Strings.GetString("ClassName.Transition");
		}
		if (element is ISFCJump)
		{
			return Strings.GetString("ClassName.Jump");
		}
		if (element is ISFCBranch)
		{
			return Strings.GetString("ClassName.Branch");
		}
		if (element is ISFCMacro)
		{
			return Strings.GetString("ClassName.Macro");
		}
		if (element is ISFCActionAssociation)
		{
			return Strings.GetString("ClassName.Action");
		}
		return null;
	}

	public Icon GetElementClassIcon(ISFCElement element)
	{
		if (element is ISFCStep)
		{
			return Strings.GetIcon("SFCStep.ico");
		}
		if (element is ISFCTransition)
		{
			return Strings.GetIcon("SFCTrans.ico");
		}
		if (element is ISFCJump)
		{
			return Strings.GetIcon("SFCJump.ico");
		}
		if (element is ISFCBranch)
		{
			return Strings.GetIcon("SFCBranch.ico");
		}
		if (element is ISFCMacro)
		{
			return Strings.GetIcon("SFCMacro.ico");
		}
		if (element is ISFCActionAssociation)
		{
			return Strings.GetIcon("SFCActionAssociation.ico");
		}
		return null;
	}
}
