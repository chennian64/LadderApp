using System;
using System.ComponentModel;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class VerticalTabPage : TabPage
{
	private bool _bBlink;

	private Timer _errorProviderBlinkTimer;

	private int _iBlinkCount;

	private IVerticalTabPageAppearance _verticalTabPageAppearance;

	private IVerticalTabPageBehavior _verticalTabPageBehavior;

	private IContainer components;

	public bool BlinkErrorProvider
	{
		get
		{
			return _bBlink;
		}
		set
		{
			_bBlink = value;
		}
	}

	public IVerticalTabPageAppearance VerticalTabPageAppearance
	{
		get
		{
			return _verticalTabPageAppearance;
		}
		set
		{
			_verticalTabPageAppearance = value;
		}
	}

	public IVerticalTabPageBehavior VerticalTabPageBehavior
	{
		get
		{
			return _verticalTabPageBehavior;
		}
		set
		{
			UnsubscribeEvents();
			_verticalTabPageBehavior = value;
			SubscribeEvents();
		}
	}

	public event BehaviorEventHandler RefreshTabPage;

	public VerticalTabPage()
	{
		InitializeComponent();
		_errorProviderBlinkTimer = new Timer();
		_errorProviderBlinkTimer.Interval = 250;
		_errorProviderBlinkTimer.Tick += errorProviderBlinkTimer_Tick;
		_iBlinkCount = 0;
	}

	public VerticalTabPage(IVerticalTabPageAppearance verticalTabPage)
		: this()
	{
		VerticalTabPageAppearance = verticalTabPage;
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	private void ErrorDetected(object sender, ErrorEventArgs e)
	{
		_errorProviderBlinkTimer.Start();
		_bBlink = true;
		if (this.RefreshTabPage != null)
		{
			this.RefreshTabPage(this, new BehaviorEventArgs());
		}
	}

	private void errorProviderBlinkTimer_Tick(object sender, EventArgs e)
	{
		_bBlink = !_bBlink;
		_iBlinkCount++;
		if (_iBlinkCount > 6)
		{
			_errorProviderBlinkTimer.Stop();
			_iBlinkCount = 0;
			_bBlink = true;
		}
		if (this.RefreshTabPage != null)
		{
			this.RefreshTabPage(this, new BehaviorEventArgs());
		}
	}

	private void ErrorResolved(object sender, ErrorEventArgs e)
	{
		_errorProviderBlinkTimer.Stop();
		_bBlink = false;
		if (this.RefreshTabPage != null)
		{
			this.RefreshTabPage(this, new BehaviorEventArgs());
		}
	}

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
	}

	private void SubscribeEvents()
	{
		if (_verticalTabPageBehavior != null)
		{
			_verticalTabPageBehavior.ErrorDetected += ErrorDetected;
			_verticalTabPageBehavior.ErrorResolved += ErrorResolved;
		}
	}

	private void UnsubscribeEvents()
	{
		if (_verticalTabPageBehavior != null)
		{
			_verticalTabPageBehavior.ErrorDetected -= ErrorDetected;
			_verticalTabPageBehavior.ErrorResolved -= ErrorResolved;
		}
	}
}
