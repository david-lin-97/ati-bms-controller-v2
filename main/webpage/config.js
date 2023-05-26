/**
 * Add gobals here
 */
var controllerId = null;
var totalCells = null;

/**
 * Initialize functions here.
 */
$(document).ready(function(){
		
	startCurrentReadingInterval();
	getHardwareSettingsInfo();	
	startCellDataReadingInterval();	 	
	
});   

/**
 * Gets the hardware settings for displaying on the web page.
 */
function getHardwareSettingsInfo()
{
	$.getJSON('/hardwareSettingsInfo', function(data)
	{
		totalCells = data["tc"];		
		controllerId = data["ci"];	
	});
	
	setTimeout(function() {
		getInitialCalibrationOffset()},10000);
		
}

/**
 * Gets the measured current readings from the current sensor.
 */
function getCurrentReadings()
{
	$.getJSON('/currentReading',function(data) {
		$("#measured_current_reading").text(data["current_reading"]);
		$("#curren_baseline_low").text(data["baseline_low"]);
		$("#curren_baseline_high").text(data["baseline_high"]);		
	});	
}

function startCurrentReadingInterval()
{
	setInterval(getCurrentReadings, 5000);
}

/**
 * Retrieves the selected data options and restarts the controller module
 */
function calibrateCurrentSensor(event)
{
	if(!confirm('Continue calibrating current sensor?')){
		e.preventDefault();
	}
	
	calibration_status = "";
	
    var xhr = new XMLHttpRequest();
    var requestURL = "/calibrateCurrentSensor";
    xhr.open('GET', requestURL, false);
    xhr.send('current_sensor_calibration_status');	

    if (xhr.readyState == 4 && xhr.status == 200) 
	{		
        var response = JSON.parse(xhr.responseText);							 
		
        if (response.current_sensor_calibration_status == 1) 
		{			
    		document.getElementById("calibrate_update_status").innerHTML = "!!! Current sensor calibration successful !!!";			
        } 
        else
		{			
			document.getElementById("calibrate_update_status").style.color = '#FF0000';
            document.getElementById("calibrate_update_status").innerHTML = "!!! Failed to calibrate current sensor !!!";
        }
    }
}

function startCellDataReadingInterval()
{
	getCellData();
	setInterval(getCellData, 5000);
}

function getCellData() {
  // Use $.getJSON() to retrieve the JSON data
  $.getJSON('/updateCellData', function (data) {
    //console.log(data);
    // Get a reference to the table body element
    const tableBodyCalib = document.getElementById('tableBodyCalib');

    // Loop through the data and create a row for each item
    data.forEach(item => {
    // Create a new table row element
    const row = document.getElementById('row-' + item.cell_id);

    // Check if the row exists
      if (row) {
      	// Get the table data elements for the cell, resistance, temperature, shunt status, and cell loop columns
        const colCell = row.cells[1];
        //const colCellTarget = row.cells[2];
		const colCellOffset = row.cells[3];
        const colResistance = row.cells[6];
        //const colResistanceTarget = row.cells[7];
		const colResistanceOffset = row.cells[8];
        const colTemperature = row.cells[11];
		//const colTemperatureTarget = row.cells[12];
		const colTemperatureOffset = row.cells[13];
        const colShuntStatus = row.cells[16];
        const colCellLoop = row.cells[17];

        // Check if the cell, resistance, temperature, shunt status, or cell loop has changed
        if (colCell.textContent !== item.cell) {
            colCell.textContent = item.cell;          
        }         

		if (colCellOffset.textContent !== item.cell_offset) {
            colCellOffset.textContent = item.cell_offset;          
        } 
		
        if (colResistance.textContent !== item.resistance) {
            colResistance.textContent = item.resistance;          
	    }

		if (colResistanceOffset.textContent !== item.resistance_offset) {
            colResistanceOffset.textContent = item.resistance_offset;          
	    }
		
        if (colTemperature.textContent !== item.temperature) {
            colTemperature.textContent = item.temperature;         
	    }

        if (colTemperatureOffset.textContent !== item.temperature_offset) {
            colTemperatureOffset.textContent = item.temperature_offset;         
	    }
		
        if (colShuntStatus.textContent !== item.shunt_status) {   
            colShuntStatus.textContent = item.shunt_status;
	    
            if (colShuntStatus.textContent !== "INACTIVE") {
		 	    colShuntStatus.style.color = '#FF0000';			
		    } else {
			    colShuntStatus.style.color = '#1d3560';
		    }
        }

        if (colCellLoop.textContent !== item.cell_loop) {
            colCellLoop.textContent = item.cell_loop;

		    if (colCellLoop.textContent !== "NO ALARM") {
		  	    colCellLoop.style.color = '#FF0000';			
		    } else {
			    colCellLoop.style.color = '#1d3560';
		    }			
        }
      // If the row does not exist yet.
      } else {
        // Create a new row for the item and append it to the table
        const newRow = tableBodyCalib.insertRow();
        newRow.id = 'row-' + item.cell_id;

        // Create the table data elements for the cell ID, cell, resistance, temperature, shunt status, and cell loop columns
        const colCellId = newRow.insertCell();
        colCellId.textContent = item.cell_id;



        const colCell = newRow.insertCell();
        colCell.textContent = item.cell;

        const colCellTarget = newRow.insertCell();
		var inputVct = document.createElement('input');
		colCellTarget.appendChild(inputVct);

		const colCellOffset = newRow.insertCell();
        colCellOffset.textContent = item.cell_offset;

		const colVoltCalibrate = newRow.insertCell();
		var buttonVcal = document.createElement('button');
		buttonVcal.setAttribute('type', 'button');
		buttonVcal.innerHTML = "calibrate";
		colVoltCalibrate.appendChild(buttonVcal);
				
		var createClickHandlerVcal = function(){
			return function(){
				//calibrateOffset(38,item.cell_id,inputVct.innerText);
				calibrateOffset(38,item.cell_id,inputVct.value);				
			};
		};
				
		buttonVcal.onclick = createClickHandlerVcal();


		const colVoltCalibReset = newRow.insertCell();
		var buttonVcr = document.createElement('button');
		buttonVcr.setAttribute('type', 'button');
		buttonVcr.innerHTML = "clear offset";
		colVoltCalibReset.appendChild(buttonVcr);
				
		var createClickHandlerVcr = function(){
			return function(){
				resetCalibOffset(38,item.cell_id);				
			};
		};
				
		buttonVcr.onclick = createClickHandlerVcr();

        
//------------------------------------------------------------------//

        const colResistance = newRow.insertCell();
        colResistance.textContent = item.resistance;

		const colResistanceTarget = newRow.insertCell();
		var inputRct = document.createElement('input');
		colResistanceTarget.appendChild(inputRct);	

        const colResistanceOffset = newRow.insertCell();
        colResistanceOffset.textContent = item.resistance_offset;

		const colResCalibrate = newRow.insertCell();
		var buttonRcal = document.createElement('button');
		buttonRcal.setAttribute('type', 'button');
		buttonRcal.innerHTML = "clear offset";
		colResCalibrate.appendChild(buttonRcal);
				
		var createClickHandlerRcal = function(){
			return function(){
				calibrateOffset(40,item.cell_id, inputRct.value);		
			};
		};
				
		buttonRcal.onclick = createClickHandlerRcal();


        const colResCalibReset = newRow.insertCell();
		var buttonRcr = document.createElement('button');
		buttonRcr.setAttribute('type', 'button');
		buttonRcr.innerHTML = "clear offset";
		colResCalibReset.appendChild(buttonRcr);
				
		var createClickHandlerRcr = function(){
			return function(){
				resetCalibOffset(40,item.cell_id);		
			};
		};
				
		buttonRcr.onclick = createClickHandlerRcr();


//------------------------------------------------------------------//

        const colTemperature = newRow.insertCell();
        colTemperature.textContent = item.temperature;

		const colTemperatureTarget = newRow.insertCell();
		var inputTct = document.createElement('input');
		colTemperatureTarget.appendChild(inputTct);	

        const colTemperatureOffset = newRow.insertCell();
        colTemperatureOffset.textContent = item.temperature_offset;

		const colTempCalibrate = newRow.insertCell();
		var buttonTcal = document.createElement('button');
		buttonTcal.setAttribute('type', 'button');
		buttonTcal.innerHTML = "clear offset";
		colTempCalibrate.appendChild(buttonTcal);
				
		var createClickHandlerTcal = function(){
			return function(){
				calibrateOffset(39,item.cell_id, inputTct.value);				
			};
		};
				
		buttonTcal.onclick = createClickHandlerTcal();


		const colTempCalibReset = newRow.insertCell();
		var buttonTcr = document.createElement('button');
		buttonTcr.setAttribute('type', 'button');
		buttonTcr.innerHTML = "clear offset";
		colTempCalibReset.appendChild(buttonTcr);
				
		var createClickHandlerTcr = function(){
			return function(){
				resetCalibOffset(39,item.cell_id);				
			};
		};
				
		buttonTcr.onclick = createClickHandlerTcr();


//------------------------------------------------------------------//

        const colShuntStatus = newRow.insertCell();
        colShuntStatus.textContent = item.shunt_status;
        if (colShuntStatus.textContent !== "INACTIVE") {
		  	colShuntStatus.style.color = '#FF0000';			
		} else {
			colShuntStatus.style.color = '#1d3560';
		}

        const colCellLoop = newRow.insertCell();
        colCellLoop.textContent = item.cell_loop;
        if (colCellLoop.textContent !== "NO ALARM") {
		  	colCellLoop.style.color = '#FF0000';			
		  } else {
			colCellLoop.style.color = '#1d3560';
		}
		
		const colReset = newRow.insertCell();
		var button = document.createElement('button');
		button.setAttribute('type', 'button');
		button.innerHTML = "Reset";
		colReset.appendChild(button);
				
		var createClickHandler = function(){
			return function(){
				resetCell(item.cell_id);				
			};
		};
		
		//colReset.onclick = createClickHandler();
		button.onclick = createClickHandler();	
		
		
		const colIdentify = newRow.insertCell();
		var buttonIdt = document.createElement('button');
		buttonIdt.setAttribute('type', 'button');
		buttonIdt.innerHTML = "Identify";
		colIdentify.appendChild(buttonIdt);
				
		var createClickHandlerIdt = function(){
			return function(){
				identifyCell(item.cell_id);				
			};
		};
				
		buttonIdt.onclick = createClickHandlerIdt();	
											
      }
    });
  })
    .fail(function (error) {
      console.error(error);
    });
}


function resetCell(id)
{	
	if(!confirm('Resetting cell id:'+id+' ?')){
		e.preventDefault();
	}
	console.log('Resetting cell id:'+id);
	$.ajax({
	url: '/api?command=rst&param1='+controllerId+'&param2='+id,
	dataType: 'json',
	method: 'POST',
	cache: false,		
	data: {'timestamp': Date.now()}
	});	
}

function identifyCell(id)
{		
	$.ajax({
	url: '/api?command=idt&param1='+controllerId+'&param2='+id+'&param3='+60,
	dataType: 'json',
	method: 'POST',
	cache: false,		
	data: {'timestamp': Date.now()}
	});	
}

function resetCalibOffset(config, id)
{	
	console.log('reset calibration offset of config '+config+' with cell id: '+id);	
	$.ajax({
	url: '/api?command=ccl&param1='+controllerId+'&param2='+id+'&param3='+config,
	dataType: 'json',
	method: 'POST',
	cache: false,		
	data: {'timestamp': Date.now()}
	});	
}

function resetCells()
{
	if(!confirm('Resetting all cells?')){
		e.preventDefault();
	}		
	$.ajax({
		url: '/api?command=rst&param1='+controllerId+'&param2=0',
		dataType: 'json',
		method: 'POST',
		cache: false,		
		data: {'timestamp': Date.now()}
	});	
}

function calibrateOffset(config, id, value)
{
	console.log('Calibration offset of config '+config+' with cell id: '+id+' value: '+value);	
	
	$.ajax({
	url: '/api?command=cal&param1='+controllerId+'&param2='+id+'&param3='+config+'&param4='+value,
	dataType: 'json',
	method: 'POST',
	cache: false,		
	data: {'timestamp': Date.now()}
	});	
	
}

function getInitialCalibrationOffset()
{
	console.log('Retrieve the initial calibration offset value. Total cells: '+totalCells);		
    for (let i = 1; i <= totalCells; i++) {
 		
		$.ajax({
			url: '/api?command=cal&param1='+controllerId+'&param2='+i+'&param3=0&param4=0',
			dataType: 'json',
			method: 'POST',
			cache: false,		
			data: {'timestamp': Date.now()}
		});
	}	
}


