using System;
using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ImplementationObject;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{32D3375E-C010-41e2-9E43-B2FBF4F2B374}")]
[StorageVersion("3.3.0.0")]
public class CFCImplementationObject : AbstractCFCImplementationObject, ICFCImplementationObject2, ICFCImplementationObject, IImplementationObject, IEmbeddedObject, IGenericObject, IArchivable, ICloneable, IComparable, ILanguageModelSnippetProvider
{
	[DefaultSerialization("AutoSizeCanvas")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private bool _bAutoSizeCanvas = true;

	[DefaultSerialization("CanvasWidth")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private int _nCanvasWidth;

	[DefaultSerialization("CanvasHeight")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private int _nCanvasHeight;

	public bool AutoSizeCanvas
	{
		get
		{
			return _bAutoSizeCanvas;
		}
		set
		{
			_bAutoSizeCanvas = value;
		}
	}

	public Size CanvasSize
	{
		get
		{
			return new Size(_nCanvasWidth, _nCanvasHeight);
		}
		set
		{
			_nCanvasWidth = value.Width;
			_nCanvasHeight = value.Height;
		}
	}

	public override string GetPositionText(long position)
	{
		ICFCItem item;
		return GetPositionTextForItem(position, out item);
	}
}
